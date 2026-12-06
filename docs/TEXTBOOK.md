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

## Candidate cross compiler

GNU GCC configured for the bare-metal `powerpc-eabi` target is a candidate
toolchain family. The target is unqualified. After confirming the MCU, verify
exact core and instruction encoding support, endianness, ABI, assembler and
linker options, and startup conventions against the relevant MCU documentation.
Inspect object attributes and disassembly before accepting any emitted code for
the target. Record the tested compiler and binutils versions and build flags.
