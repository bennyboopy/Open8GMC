# Open8GMC engineering textbook

## Host safety model

Initialization requests that the hardware abstraction layer disable every
actuator and returns whether the backend confirmed the request. Entering safe
state repeats the request. Reporting a fault latches a software fault and
requests safe state again. A missing callback or a failed request clears the
current disable confirmation and latches a disable fault. A successful retry
updates the confirmation while preserving fault history for the instance.
Initialization starts a fresh instance and resets that history.

The backend has a single actuator operation, disable. Host tests model both
successful and failed disable requests. The result describes the mock backend's
response and provides no evidence about physical pins, external drivers, or
actuator power. The interface assumes a valid firmware instance, serialized
calls, and a backend context that stays alive for that instance.

## Candidate MCU and memory

The MPC5565 is a high-confidence candidate for the MM8GMC HW550. TinyFlash
lists that pairing for the US Fiat 500 MultiAir, and AutoTuner corroborates the
8GMC family pairing. The spare HW550's package markings and mask revision
remain unverified. [TinyFlash compatibility list](https://www.turbolapaka.eu/tinyflash/car-models) ·
[AutoTuner 8GMC listing](https://www.autotuner.com/pages/ecu/marelli-8gmc-mpc5565)

NXP documents an e200z6 Power Architecture core, 2 MiB embedded flash,
80 KiB SRAM, an 8 KiB unified cache, one 32-channel eTPU engine, and three
FlexCAN controllers. Flash and SRAM have ECC. Table 1-3 gives the inclusive
silicon address ranges below.
[NXP product brief](https://www.nxp.com/docs/en/product-brief/MPC5565PB.pdf) ·
[MPC5565 reference manual](https://www.nxp.com/docs/pcn_attachments/15164_MPC5565RM.pdf)

| Silicon region | Inclusive addresses | Capacity |
| --- | --- | --- |
| Main flash | `0x0000_0000`–`0x001F_FFFF` | 2 MiB |
| Standby-powered SRAM | `0x4000_0000`–`0x4000_7FFF` | 32 KiB |
| Remaining internal SRAM | `0x4000_8000`–`0x4001_3FFF` | 48 KiB |

For [RE-001](https://github.com/bennyboopy/Open8GMC/issues/3), photograph and
transcribe the MCU markings from the spare HW550 and check the package and
mask revision against NXP documentation. Establish raw image coverage and
map file offsets to device addresses using authorized offline evidence.
OEM partitions, boot entry, pin mux, board clocks, watchdog configuration,
external drivers, and actuator routing all require separate evidence.

## Candidate cross compiler

GNU GCC configured for the bare-metal `powerpc-eabi` target is a candidate
toolchain family. The target is unqualified. After confirming the MCU, verify
exact core and instruction encoding support, endianness, ABI, assembler and
linker options, and startup conventions against the relevant MCU documentation.
Inspect object attributes and disassembly before accepting any emitted code for
the target. Record the tested compiler and binutils versions and build flags.
