# Open8GMC

Open8GMC is an independent replacement firmware project for the Magneti Marelli
MM8GMC HW550. v0.01 is a host-only C11 foundation. It has no target image,
flashing procedure, or actuator enable path.

## Build and test

Install GNU Make and a host C11 compiler such as GCC. From the repository root:

```sh
make clean
make test
```

The command builds and runs `build/test_firmware`. The tests use a simulated
actuator backend and require no ECU or cross compiler. Set `CC` to select a
different host compiler and run `make clean` before rebuilding with changed flags.

See the [textbook](docs/TEXTBOOK.md) for the safety model,
[hardware register](docs/HARDWARE_REGISTER.md) for target unknowns,
[evidence register](docs/EVIDENCE_REGISTER.md) for provenance and licensing,
[roadmap](docs/ROADMAP.md) for milestone gates, and
[changelog](docs/CHANGELOG.md) for changes.

## Local inputs

Keep authorized OEM images and EEPROM dumps outside the checkout when possible.
The root-level `local-inputs/` directory is ignored as a convenience for local
analysis. Git ignore rules do not enforce access or prevent forced additions.
Review staged files and keep OEM binaries, EEPROM dumps, VINs, credentials,
and raw excerpts out of commits.
