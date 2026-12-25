# Offline HIL timing records

[RE-020](https://github.com/bennyboopy/Open8GMC/issues/31) defines an
evidence contract for hardware-in-the-loop (HIL) planning. The validator
compares two local files. A passing record only means that the submitted
evidence satisfies its timing scenario and declared prerequisites. The
tool cannot verify declarations independently, authorize a test, command
equipment, clear faults or grant restart permission.

## Run the synthetic example

From the repository root, use Python 3.8 or later and the standard library.

```sh
python3 -m tools.hil examples/hil/record.json examples/hil/trace.json
python3 -m unittest discover -s tests -p 'test_hil.py'
```

On Windows use `py -3` in place of `python3`. The
[record](../examples/hil/record.json) and [trace](../examples/hil/trace.json)
are entirely fabricated, including the HIL-1 prerequisites, instrument,
diagnostic entry and revision hashes. Two trials yield peak errors of
50 and 80 ns and a worst repeatability span of 50 ns. No bench was used.
Keep real captures and identifying information outside the checkout.

## Fixture boundaries

A Windows host can describe runs and collect logs. Individual edges need
a hardware timebase, for example a separately qualified MCU or FPGA.
An Arduino-class board remains a candidate until its exact clock, jitter
and electrical interfaces are characterized. A separately calibrated
scope or logic analyzer supplies timing evidence. Keep timing, protected
signal conditioning, measurement, and reviewed fault insertion separate.
No direct GPIO, unknown-net drive, direct shorts or unqualified stimulus.
Any CANalyst-II observation depends on verifying its actual mode, isolation
and termination. A silent capture device cannot supply an ACK.

Qualification requires a verified spare and breakout map, qualified
current-limited power and recovery, independent emergency stop and energy
isolation. Exclude the vehicle and all real actuator loads throughout.
A software indication cannot establish physical isolation. Preserve all
DTCs for separate review. No diagnostic suppression, live control or road
operation belongs to this contract.

## Stage checks

The manifest includes the current mode and **all** cumulative checks
through the selected stage. Each value must be JSON `true`. Use only the
current mode. A prior stage's `hil_N_passed` records an independently
reviewed prerequisite, never a promotion by this tool.

| Stage | Current mode | Additional cumulative checks |
| --- | --- | --- |
| 0 | `host_replay` | `vehicle_disconnected`, `real_loads_absent`, `independent_isolation` modeled in replay |
| 1 | `unconnected_generator` | `hil_0_passed`, `independent_timing`, `emergency_stop` |
| 2 | `passive_stock` | `hil_1_passed`, `wiring_verified`, `power_verified`, `protected_interfaces`, `capture_mode_verified` |
| 3 | `target_inhibited` | `hil_2_passed`, `specimen_verified`, `toolchain_qualified`, `startup_qualified`, `supervision_qualified`, `flexcan_qualified`, `recovery_verified` |
| 4 | `protected_dummy_loads` | `hil_3_passed`, `actuator_characterization` (RE-021), `hazard_review` |

HIL-2 is passive stock observation only. HIL-3 requires the evidence in
#3, #21, #28, #29 and #30. HIL-4 is reserved for separately reviewed,
protected dummy loads, with real actuator energy still isolated. All
physical stages remain unverified.

## File contract

Use the example's exact field names. Duplicate keys and extra fields are
rejected. Times and limits use unsigned 64-bit integers unless explicitly
signed. Whitespace around identifiers is invalid.

- `manifest` records stage, checks, firmware/config/fixture SHA-256
  revisions, distinct logical CKP and CMP measurement channel labels, and
  the instrument, calibration certificate ID, calibration validity
  (inclusive start, exclusive expiry in UTC Unix seconds), resolution,
  offset and uncertainty terms. No mapping identifies physical pins.
- `scenario` records an ID, inclusive absolute edge-error limit and
  maximum sample age in ns, required trial count and expected edges.
  Each edge uses a logical signal and a trial-relative `at_ns`. Times
  may tie across channels in declared order. Use 720-degree CMP timing
  separately from the crank schedule. No fixed cam phase is supplied.
- `result` contains operator notes and the lowercase SHA-256 of the exact
  raw UTF-8 trace bytes, including line endings. Use `null` for an
  unavailable digest. The trace's `contract_sha256` binds the originally
  planned manifest and scenario to the capture. Compute it with
  `tools.hil.contract_sha256(manifest, scenario)` before the run. It hashes
  the ASCII JSON array of those two objects with sorted keys, ASCII
  escaping and no spaces. Hashes support traceability, without proving
  who made the measurements.
- The trace repeats observed revisions and instrument ID, records the
  UTC capture interval, an explicit safe stop, continuous real-output
  inhibition, reset status and the complete diagnostic list. Each trial
  contains observed edges in acquisition order. Pair each edge by its
  zero-based expected index and channel. Preserve extra edges as
  repeated or out-of-range indices. The validator never shifts subsequent
  matches to hide a lost edge. Each trial restarts the relative clock.
  `read_ns` is the observation time on the same clock as the measured
  `at_ns`. Both clocks must be nondecreasing and age is their difference.

## Timing and decision rule

For a synthetic 60-slot wheel, one slot spans 6 crank degrees and takes
`1,000,000 / RPM` microseconds. Example periods at 800, 3000 and 6500 RPM
are 1250, 333.33 and 153.85 µs. Two omitted teeth give a three-slot gap.
At 6500 RPM one microsecond corresponds to 0.039 crank degrees. At HIL-1
only, the provisional generator objective caps the selected peak limit at
2000 ns. Actual geometry, input thresholds, phase and ECU timing tolerance
remain unknown. Other stages require their own explicit criteria.

For each edge compute `error = observed - offset - expected` in ns.
The signed 64-bit offset is the measured clock minus the reference.
Use independent, non-overlapping uncertainty contributions. A conservative
bound `U` sums instrument uncertainty, alignment uncertainty and half the
resolution rounded up. Let `P` be the largest absolute error over all trials.

- `P + U <= limit` meets the timing criterion.
- `P - U > limit` fails the timing criterion.
- An interval that crosses the limit is inconclusive.

The phase error vector tracks cumulative deviation from the planned
schedule. Drift is the last error minus the first. Interval jitter span is
the range of successive changes in error. Repeatability is the greatest
across-trial spread at a common index. Undefined metrics use JSON `null`.
Missing and extra edges are counted separately.

A mismatch, fault, reset, stale sample, malformed record, failed gate or
unconfirmed safe stop fails the record. Missing raw evidence or gate,
out-of-date calibration and uncertain timing yield inconclusive results
unless a failure is known. Only a complete passing report returns status
0. Failure returns 1. Inconclusive results and CLI input errors return 2.
