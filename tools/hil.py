"""Grade a local HIL timing record. No connectivity or output authorization."""

import argparse
from dataclasses import asdict, dataclass
import hashlib
import json
from pathlib import Path

from tools.evidence import Revisions, Verdict, is_sha256


# Cumulative qualifications, plus restrictions specific to the current stage.
GATES = (
    {"vehicle_disconnected", "real_loads_absent", "independent_isolation"},
    {"hil_0_passed", "independent_timing", "emergency_stop"},
    {"hil_1_passed", "wiring_verified", "power_verified", "protected_interfaces",
     "capture_mode_verified"},
    {"hil_2_passed", "specimen_verified", "toolchain_qualified", "startup_qualified",
     "supervision_qualified", "flexcan_qualified", "recovery_verified"},
    {"hil_3_passed", "actuator_characterization", "hazard_review"},
)
GENERATOR_OBJECTIVE_NS = 2000  # Provisional HIL-1 criterion from RE-020.
MODES = ("host_replay", "unconnected_generator", "passive_stock", "target_inhibited",
         "protected_dummy_loads")


@dataclass(frozen=True)
class Report:
    verdict: Verdict
    reasons: tuple
    metrics: dict


def _fields(obj, fields):
    if type(obj) is not dict or obj.keys() != set(fields.split()):
        raise ValueError("expected fields " + fields)


def _integer(value, minimum=0, maximum=2**64 - 1):
    if type(value) is not int or not minimum <= value <= maximum:
        raise ValueError("invalid integer or timestamp")
    return value


def _label(value):
    if type(value) is not str or not value.strip() or value != value.strip():
        raise ValueError("invalid label")
    return value


def _unique(pairs):
    obj = dict(pairs)
    if len(obj) != len(pairs):
        raise ValueError("duplicate JSON field")
    return obj


def _parse(data):
    return json.loads(data.decode("utf-8"), object_pairs_hook=_unique)


def contract_sha256(manifest, scenario):
    """Bind a trace to the planned mapping, stage, timing criteria and revisions."""
    canonical = json.dumps([manifest, scenario], sort_keys=True, separators=(",", ":"),
                           ensure_ascii=True, allow_nan=False)
    return hashlib.sha256(canonical.encode("ascii")).hexdigest()


def _revisions(obj):
    _fields(obj, "firmware_sha256 config_sha256 fixture_sha256")
    return Revisions(**obj)


def _instrument(obj):
    _fields(obj, "id calibration_id valid_from_utc_s expires_utc_s resolution_ns "
                 "uncertainty_ns offset_ns alignment_uncertainty_ns")
    _label(obj["id"])
    _label(obj["calibration_id"])
    start = _integer(obj["valid_from_utc_s"])
    _integer(obj["expires_utc_s"], start + 1)
    _integer(obj["offset_ns"], -(2**63), 2**63 - 1)
    return ((_integer(obj["resolution_ns"], 1) + 1) // 2
            + _integer(obj["uncertainty_ns"]) + _integer(obj["alignment_uncertainty_ns"]))


def _plan(manifest, scenario, failures, gaps):
    _fields(manifest, "stage revisions mapping gates instrument")
    stage = _integer(manifest["stage"], 0, len(GATES) - 1)
    _revisions(manifest["revisions"])
    gates = manifest["gates"]
    required = set.union(*GATES[:stage + 1]) | {MODES[stage]}
    if type(gates) is not dict or gates.keys() - required:
        raise ValueError("unknown prerequisite or wrong stage mode")
    for key in sorted(required):
        if key not in gates:
            gaps.append("missing prerequisite " + key)
        elif gates[key] is not True:
            failures.append("failed prerequisite " + key)

    mapping = manifest["mapping"]
    _fields(mapping, "ckp cmp")
    if _label(mapping["ckp"]) == _label(mapping["cmp"]):
        raise ValueError("duplicate channel mapping")

    _fields(scenario, "id limit_ns max_age_ns repeats expected")
    _label(scenario["id"])
    limit = _integer(scenario["limit_ns"])
    if stage == 1 and limit > GENERATOR_OBJECTIVE_NS:
        raise ValueError("HIL-1 limit exceeds provisional generator objective")
    _integer(scenario["max_age_ns"])
    _integer(scenario["repeats"], 1)
    if type(scenario["expected"]) is not list or not scenario["expected"]:
        raise ValueError("empty or invalid schedule")
    previous = -1
    last = {}
    for event in scenario["expected"]:
        _fields(event, "signal at_ns")
        signal = _label(event["signal"])
        at = _integer(event["at_ns"])
        if signal not in mapping or at < previous or at == last.get(signal):
            raise ValueError("unmapped, duplicate or regressing schedule")
        previous = last[signal] = at


def _trial(events, mapping, scenario, instrument, failures):
    if type(events) is not list:
        raise ValueError("expected event list")
    expected = scenario["expected"]
    phase = [None] * len(expected)
    extra = 0
    last_index = last_at = last_read = -1
    last_channel_edge = {}
    for event in events:
        _fields(event, "index channel at_ns read_ns")
        index = _integer(event["index"])
        at = _integer(event["at_ns"])
        read = _integer(event["read_ns"])
        if at < last_at or read < last_read or read < at:
            raise ValueError("capture clock regression")
        last_at, last_read = at, read
        if read - at > scenario["max_age_ns"]:
            failures.add("stale signal")
        channel = _label(event["channel"])
        if last_channel_edge.get(channel) == at:
            failures.add("duplicate channel edge")
        last_channel_edge[channel] = at
        if index >= len(expected) or phase[index] is not None:
            extra += 1
            continue
        if index < last_index:
            failures.add("event order mismatch")
        last_index = index
        target = expected[index]
        if channel != mapping[target["signal"]]:
            failures.add("channel mismatch")
        phase[index] = at - instrument["offset_ns"] - target["at_ns"]
    missing = phase.count(None)
    if missing or extra:
        failures.add("missing or extra events")
    errors = [e for e in phase if e is not None]
    steps = [b - a for a, b in zip(errors, errors[1:])] if not missing else []
    return {
        "missing": missing, "extra": extra, "phase_error_ns": phase,
        "peak_ns": max(map(abs, errors), default=None),
        "drift_ns": errors[-1] - errors[0] if steps else None,
        "interval_jitter_span_ns": max(steps) - min(steps) if steps else None,
    }


def _measure(trace, manifest, scenario, uncertainty, metrics, failures, gaps):
    _fields(trace, "contract_sha256 revisions instrument_id started_utc_s ended_utc_s "
                   "safe_stop inhibited reset dtcs trials")
    instrument = manifest["instrument"]
    if _revisions(trace["revisions"]) != _revisions(manifest["revisions"]):
        failures.append("revision mismatch")
    if trace["contract_sha256"] != contract_sha256(manifest, scenario):
        failures.append("contract digest mismatch")
    if trace["instrument_id"] != instrument["id"]:
        failures.append("instrument mismatch")
    start = _integer(trace["started_utc_s"])
    end = _integer(trace["ended_utc_s"], start)
    if start < instrument["valid_from_utc_s"] or end >= instrument["expires_utc_s"]:
        gaps.append("outside calibration validity")
    if trace["safe_stop"] is not True or trace["inhibited"] is not True:
        failures.append("unconfirmed safe stop or inhibition")
    if trace["reset"] is not False:
        failures.append("reset or unknown reset status")
    if type(trace["dtcs"]) is not list:
        raise ValueError("missing diagnostic log")
    metrics["dtcs"] = [_label(code) for code in trace["dtcs"]]
    if type(trace["trials"]) is not list or not trace["trials"]:
        raise ValueError("missing trials")

    if len(trace["trials"]) != scenario["repeats"]:
        failures.append("trial count mismatch")

    faults = set()
    trials = [_trial(events, manifest["mapping"], scenario, instrument, faults)
              for events in trace["trials"]]
    failures.extend(sorted(faults))
    metrics["trials"] = trials
    metrics["repeatability_span_ns"] = None
    if len(trials) > 1 and not faults:
        phases = zip(*(trial["phase_error_ns"] for trial in trials))
        metrics["repeatability_span_ns"] = max(max(row) - min(row) for row in phases)

    peak = max((t["peak_ns"] for t in trials if t["peak_ns"] is not None), default=None)
    if peak is not None:
        if peak - uncertainty > scenario["limit_ns"]:
            failures.append("edge exceeds timing limit")
        elif peak + uncertainty > scenario["limit_ns"]:
            gaps.append("uncertainty crosses timing limit")


def validate(manifest, scenario, result, raw_evidence):
    """Evaluate a record and its exact UTF-8 JSON capture bytes. Failures dominate gaps."""
    failures, gaps = [], []
    metrics = {}
    try:
        _plan(manifest, scenario, failures, gaps)
        instrument = manifest["instrument"]
        uncertainty = _instrument(instrument)
        metrics.update(stage=manifest["stage"], scenario_id=scenario["id"],
                       revisions=asdict(_revisions(manifest["revisions"])),
                       instrument_id=instrument["id"], calibration_id=instrument["calibration_id"],
                       resolution_ns=instrument["resolution_ns"], offset_ns=instrument["offset_ns"],
                       limit_ns=scenario["limit_ns"],
                       combined_uncertainty_ns=uncertainty)
        _fields(result, "raw_sha256 operator_notes")
        _label(result["operator_notes"])
        digest = result["raw_sha256"]
        if digest is not None and not is_sha256(digest):
            raise ValueError("invalid raw SHA-256")
        if digest is None or raw_evidence is None or raw_evidence == b"":
            gaps.append("missing raw evidence or digest")
        elif type(raw_evidence) is not bytes or hashlib.sha256(raw_evidence).hexdigest() != digest:
            failures.append("raw evidence digest mismatch")
        else:
            metrics["raw_sha256"] = digest
            _measure(_parse(raw_evidence), manifest, scenario, uncertainty, metrics, failures, gaps)
    except (ValueError, RecursionError) as error:
        failures.append(str(error))
    verdict = Verdict.FAIL if failures else Verdict.INCONCLUSIVE if gaps else Verdict.PASS
    return Report(verdict, tuple(failures + gaps), metrics)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("record", type=Path)
    parser.add_argument("trace", type=Path)
    args = parser.parse_args()
    try:
        record = _parse(args.record.read_bytes())
        _fields(record, "manifest scenario result")
        try:
            raw = args.trace.read_bytes()
        except FileNotFoundError:
            raw = None
        report = validate(record["manifest"], record["scenario"], record["result"], raw)
    except (OSError, ValueError, RecursionError) as error:
        parser.error(str(error))
    print(json.dumps(asdict(report), indent=2))
    return {Verdict.PASS: 0, Verdict.FAIL: 1, Verdict.INCONCLUSIVE: 2}[report.verdict]


if __name__ == "__main__":
    raise SystemExit(main())
