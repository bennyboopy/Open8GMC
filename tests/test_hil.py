from dataclasses import asdict
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import unittest

from tools.evidence import Revisions, Verdict
from tools.hil import GATES, MODES, contract_sha256, validate


EXAMPLES = Path(__file__).resolve().parents[1] / "examples" / "hil"


class HilTests(unittest.TestCase):
    def setUp(self):
        record = json.loads((EXAMPLES / "record.json").read_bytes())
        self.manifest = record["manifest"]
        self.scenario = record["scenario"]
        self.result = record["result"]
        self.raw = (EXAMPLES / "trace.json").read_bytes()
        self.trace = json.loads(self.raw)
        self.trial = self.trace["trials"][0]

    def grade(self, rebind=True):
        if rebind:
            self.trace["contract_sha256"] = contract_sha256(self.manifest, self.scenario)
        raw = json.dumps(self.trace).encode()
        result = dict(self.result, raw_sha256=hashlib.sha256(raw).hexdigest())
        return validate(self.manifest, self.scenario, result, raw)

    def test_example_is_reproducible_without_hardware(self):
        report = validate(self.manifest, self.scenario, self.result, self.raw)
        self.assertEqual(report.verdict, Verdict.PASS)
        self.assertEqual(report, validate(self.manifest, self.scenario, self.result, self.raw))
        self.assertFalse(hasattr(report, "authorized"))
        self.assertEqual(report.metrics["dtcs"], ["MOCK-DIAGNOSTIC"])
        self.assertEqual(report.metrics["repeatability_span_ns"], 50)
        self.assertEqual(report.metrics["combined_uncertainty_ns"], 100)
        self.assertEqual(report.metrics["trials"][0], {
            "missing": 0, "extra": 0, "phase_error_ns": [10, -10, 30, 50],
            "peak_ns": 50, "drift_ns": 40, "interval_jitter_span_ns": 60})
        cli = subprocess.run([sys.executable, "-m", "tools.hil", EXAMPLES / "record.json",
                              EXAMPLES / "trace.json"], capture_output=True, check=True)
        self.assertEqual(json.loads(cli.stdout), json.loads(json.dumps(asdict(report))))

    def test_uncertainty_and_inclusive_limits(self):
        for error, verdict in ((1900, Verdict.PASS), (1901, Verdict.INCONCLUSIVE),
                               (-2000, Verdict.INCONCLUSIVE), (2100, Verdict.INCONCLUSIVE),
                               (-2101, Verdict.FAIL)):
            with self.subTest(error=error):
                at = self.scenario["expected"][0]["at_ns"] + 300 + error
                self.trial[0].update(at_ns=at, read_ns=at + self.scenario["max_age_ns"])
                self.assertEqual(self.grade().verdict, verdict)

    def test_generator_objective_is_stage_specific(self):
        self.scenario["limit_ns"] = 2001
        self.assertEqual(self.grade().verdict, Verdict.FAIL)
        self.manifest.update(stage=0, gates=dict.fromkeys(GATES[0] | {"host_replay"}, True))
        self.assertEqual(self.grade().verdict, Verdict.PASS)

    def test_calibration_window_and_timebase(self):
        self.trace["ended_utc_s"] = self.manifest["instrument"]["expires_utc_s"]
        self.assertEqual(self.grade().verdict, Verdict.INCONCLUSIVE)
        self.trace["ended_utc_s"] = self.trace["started_utc_s"] - 1
        self.assertEqual(self.grade().verdict, Verdict.FAIL)
        self.trace["ended_utc_s"] = self.trace["started_utc_s"] + 1
        self.trace["instrument_id"] = "another"
        self.assertIn("instrument mismatch", self.grade().reasons)

    def test_all_stages_enforce_earlier_gates(self):
        for stage, mode in enumerate(MODES):
            gates = dict.fromkeys(set.union(*GATES[:stage + 1]) | {mode}, True)
            self.manifest.update(stage=stage, gates=gates)
            self.assertEqual(self.grade().verdict, Verdict.PASS)
            for key in sorted(gates):
                with self.subTest(stage=stage, gate=key):
                    gates[key] = False
                    self.assertEqual(self.grade().verdict, Verdict.FAIL)
                    del gates[key]
                    self.assertEqual(self.grade().verdict, Verdict.INCONCLUSIVE)
                    gates[key] = True
        gates["passive_stock"] = True
        self.assertEqual(self.grade().verdict, Verdict.FAIL)

    def test_failed_inhibit_dominates_missing_evidence(self):
        for missing in (None, b""):
            report = validate(self.manifest, self.scenario, self.result, missing)
            self.assertEqual(report.verdict, Verdict.INCONCLUSIVE)
        self.manifest["gates"]["independent_isolation"] = False
        report = validate(self.manifest, self.scenario, self.result, None)
        self.assertEqual(report.verdict, Verdict.FAIL)
        self.assertIn("failed prerequisite independent_isolation", report.reasons)

    def test_evidence_bytes_and_contract_must_match(self):
        self.assertEqual(validate(self.manifest, self.scenario, self.result,
                                  self.raw + b" ").verdict, Verdict.FAIL)
        bad = b'{"reset":true,"reset":false}'
        result = dict(self.result, raw_sha256=hashlib.sha256(bad).hexdigest())
        self.assertIn("duplicate JSON field", validate(self.manifest, self.scenario,
                                                       result, bad).reasons)
        self.scenario["limit_ns"] -= 1
        self.assertIn("contract digest mismatch", self.grade(rebind=False).reasons)
        self.result["raw_sha256"] = None
        self.assertEqual(validate(self.manifest, self.scenario, self.result,
                                  self.raw).verdict, Verdict.INCONCLUSIVE)

    def test_mixed_revisions_and_unknown_limits(self):
        for key in self.trace["revisions"]:
            revisions = self.trace["revisions"]
            original = revisions[key]
            revisions[key] = "f" * 64
            self.assertIn("revision mismatch", self.grade().reasons)
            revisions[key] = original
        for malformed in ("abc", "A" * 64, 0, None):
            with self.assertRaises(ValueError):
                Revisions(malformed, "a" * 64, "b" * 64)
        for invalid in (True, -1, 1.0, 2**64, None, "1000"):
            self.scenario["limit_ns"] = invalid
            self.assertEqual(self.grade().verdict, Verdict.FAIL)

    def test_mapping_and_schedule_validation(self):
        self.manifest["mapping"]["cmp"] = "A"
        self.assertEqual(self.grade().verdict, Verdict.FAIL)
        self.manifest["mapping"]["cmp"] = "B"
        self.trial[0]["channel"] = "B"
        self.assertIn("channel mismatch", self.grade().reasons)
        self.scenario["expected"][1]["at_ns"] = 0
        self.assertIn("unmapped, duplicate or regressing schedule", self.grade().reasons)
        self.scenario["expected"] = []
        self.assertEqual(self.grade().verdict, Verdict.FAIL)

    def test_missing_extra_and_swapped_events(self):
        self.trial[0]["index"], self.trial[1]["index"] = 1, 0
        self.assertIn("event order mismatch", self.grade().reasons)
        self.trial[0]["index"], self.trial[1]["index"] = 0, 1
        self.trial.pop(1)
        self.trial.append(dict(self.trial[-1], index=10))
        report = self.grade()
        self.assertEqual(report.verdict, Verdict.FAIL)
        self.assertEqual(report.metrics["trials"][0]["missing"], 1)
        self.assertEqual(report.metrics["trials"][0]["extra"], 1)
        self.assertIsNone(report.metrics["repeatability_span_ns"])
        self.trace["trials"].pop(0)
        self.assertIn("trial count mismatch", self.grade().reasons)

    def test_regression_and_stale_data(self):
        original = self.trial[1].copy()
        for key in ("at_ns", "read_ns"):
            self.trial[1][key] = 0
            self.assertIn("capture clock regression", self.grade().reasons)
            self.trial[1].update(original)
        self.trial[1]["read_ns"] += self.scenario["max_age_ns"]
        self.assertIn("stale signal", self.grade().reasons)

    def test_reset_safe_stop_and_unsupported_authorization(self):
        for key, value in (("reset", True), ("safe_stop", False), ("inhibited", False),
                           ("reset", 0), ("inhibited", 1)):
            original = self.trace[key]
            self.trace[key] = value
            self.assertEqual(self.grade().verdict, Verdict.FAIL)
            self.trace[key] = original
        self.trace["outputs_authorized"] = True
        self.assertEqual(self.grade().verdict, Verdict.FAIL)
