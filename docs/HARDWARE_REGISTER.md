# Hardware register

| Item | Status | Evidence required |
| --- | --- | --- |
| ECU and board revision | Project target, unverified specimen | Document ECU label and PCB revision from the same specimen. |
| MCU part and revision | MPC5565 hypothesis | Record the MCU package markings, corroborate them against manufacturer documentation, and verify the device identifier when available. |
| Memory layout | Unresolved | Reconcile the verified MCU memory map, board configuration, and original image metadata from authorized offline analysis. Establish region boundaries, reset entry, vector placement, reserved regions, and image format. |
| Startup and reset behavior | Unresolved | Verify boot configuration, initial execution mode, and startup sequence with hardware and original image evidence. |
| Actuator disable behavior | Unverified on hardware | Establish reset and unpowered behavior for the outputs and external drivers on an isolated bench with actuator loads disconnected. |
| Recovery | Unverified | Record a verified recovery path and evidence that the specimen can be restored before target-image work. |

The target has no assigned addresses, linker script, or register mappings.
