# Changelog

## v0.01

- Added a C11 host build and a disable-only actuator abstraction.
- Added tests for initialization, repeated safe-state requests, backend failures,
  fault latching, and retry behavior.
- Documented the candidate toolchain, hardware evidence gaps, and target
  qualification gates.
- Recorded RE-001 source evidence, candidate silicon memory ranges, and
  specimen verification requirements.
- Addressed QA-001 with additional fault and reinitialization coverage, a
  public HAL confirmation contract, and local input guidance.
- Added a local-only stock image inventory tool and synthetic tests. Recorded
  the historical startup anchors and the evidence still needed to verify them.
- Corrected the candidate MPC5565 eTPU inventory and added a host-only model
  for exclusive channel allocation, with tests.
- Added mock-only MAP, TIP, and BARO acquisition and configurable pressure
  conversion, with electrical, freshness, and saturation checks.
- Added host-only synthetic crank/cam trigger replay and 360/720-degree
  synchronization tests.
- Added host-only MultiAir interval and angle/time checks with synthetic
  ownership, trigger replay, driver status and independent lift observations.
- Added offline Classic CAN capture inventory and timestamped mock engine
  and transmission application samples.
- Added host fuel, spark, torque and throttle models, the schema 1 codec and
  mock slot transactions, and optional object-only VLE qualification probes.
- Checked torque units and every efficiency and loss cell before reporting
  an estimate. Tightened replay clock, frame and calibration ID validation.
- Corrected simulated throttle effort during integral saturation and documented
  the pressure difference result contract.
- Added the offline Tkinter calibration editor with strict cell validation,
  last-change undo, baseline comparison, and atomic Save As.
- Preserved the active mock calibration when slots share a reference.
  Rejected untyped CAN inputs, ambiguous Studio cell IDs and edits that
  would silently round a nonzero number to zero.
- Added host startup and task deadline checks, latched reset and power
  faults, independent inhibit checks and mock watchdog eligibility.
- Added an offline HIL record validator, synthetic fixture and uncertainty
  checks for staged timing evidence.
