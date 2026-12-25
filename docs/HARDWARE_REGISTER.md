# Hardware register

| Item | Status | Evidence required |
| --- | --- | --- |
| ECU and board revision | Project target, unverified specimen | Document ECU label and PCB revision from the same specimen. |
| MCU part and revision | MPC5565 high-confidence candidate, specimen unverified | Photograph and transcribe the MCU markings from the spare HW550 and verify package and mask revision against NXP documentation. [RE-001](https://github.com/bennyboopy/Open8GMC/issues/3) |
| Memory layout | Unresolved | Reconcile the verified MCU memory map, board configuration, and original image metadata from authorized offline analysis. Establish region boundaries, reset entry, vector placement, reserved regions, and image format. |
| Startup and reset behavior | Unresolved | Verify boot configuration, initial execution mode, and startup sequence with hardware and original image evidence. |
| Actuator disable behavior | Unverified on hardware | Establish reset and unpowered behavior for the outputs and external drivers on an isolated bench with actuator loads disconnected. |
| Recovery | Unverified | Record a verified recovery path and evidence that the specimen can be restored before target-image work. |

The [textbook](TEXTBOOK.md#candidate-mcu-and-memory) records manufacturer
silicon ranges for reference. Target addresses, the linker layout, and register
mappings remain unresolved.

## Specimen PCB inventory

First document power rails and sequencing, reset, clock sources, watchdog
connections, and the CAN path including the transceiver and termination.
Record markings and routing for the EEPROM, injector, ignition and MultiAir
power stages, throttle H-bridge, and sensor front ends. Record unknown
part numbers, signal polarity, serial commands, and electrical behavior as
open evidence items. Keep all actuator loads disconnected during the first
target bring-up. [RE-004/005](https://github.com/bennyboopy/Open8GMC/issues/5)

For pressure acquisition, verify the eQADC configuration, ADC reference,
front-end gain and offset, safe connector stimulus limits, sensor datasheet,
and powered channel mapping. BARO connector routing remains unresolved.
[RE-006](https://github.com/bennyboopy/Open8GMC/issues/8)

For the throttle, identify the fitted bridge and MCU routing. Measure
APP/TPS curves, spring rest, reference supplies, current and motor behavior
on an isolated protected fixture. Independently verify shutdown and fault
reaction and complete a system-level hazard review before target operation.

For [RE-018](https://github.com/bennyboopy/Open8GMC/issues/29), record the
fitted power and supervision ICs and oscillator markings on the spare ECU.
Trace supply, reset and output-enable paths with power off. Correlate
rail, current, clock and reset measurements with passive observations only
after power, recovery, protection and physical isolation are qualified,
with all actuator loads disconnected. Record pin ownership, waveform
uncertainty and relevant datasheets and errata. Keep unknown nets undriven
and the spare isolated from the vehicle.
