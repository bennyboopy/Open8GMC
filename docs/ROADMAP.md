# Roadmap

## v0.01 host foundation

Build and run the safe-state and fault tests on a host. Record hardware
hypotheses, evidence gaps, and source provenance. Track review in
[FW-001](https://github.com/bennyboopy/Open8GMC/issues/1).

[RE-007](https://github.com/bennyboopy/Open8GMC/issues/9) supports hypothetical
MultiAir windows in host replay. Physical interpretation requires resolved
channel ownership, cylinder mapping and independently measured electrical
and hydraulic response. Keep these gates separate from the synthetic replay
in [RE-015](https://github.com/bennyboopy/Open8GMC/issues/20).

## Target qualification

[RE-001](https://github.com/bennyboopy/Open8GMC/issues/3) tracks specimen
identification and verification of raw image coverage and address mapping.
The next dependency, RE-002, covers offline image inventory and OEM partition
reconstruction. Verify recovery and startup and memory layout evidence before
beginning a target build. Qualify the cross compiler against the confirmed
device.

Host torque and throttle simulations use synthetic characterization. Target
integration requires dyno characterization, verified routing and
independently validated shutdown and torque mitigation.

The host calibration codec and stored generations precede the offline
Studio editor. Activation requires a separate reviewed protocol.

Studio v0.01 covers offline schema-driven editing. Dashboard and live
transports depend on a stable telemetry interface and separate review.

[RE-018](https://github.com/bennyboopy/Open8GMC/issues/29) supplies host
task and reset supervision. [RE-017](https://github.com/bennyboopy/Open8GMC/issues/28)
still needs qualified power, clock, watchdog and recovery evidence and
independent physical output isolation across early startup.

## Staged fixture validation

[RE-020](HIL.md) starts with host replay. Next, the unconnected generator
needs independent timing and calibration evidence. Passive stock observation
requires verified wiring and power. Target HIL depends on #21, #28, #29,
#30, recovery and independent isolation. Protected dummy loads require
separate RE-021 characterization and hazard review.
