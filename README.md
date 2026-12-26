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

The command builds and runs the C host tests, including fuel, spark, torque
and throttle simulation. The firmware tests use a simulated actuator backend
and require no ECU or cross compiler. Set `CC` to select a
different host compiler and run `make clean` before rebuilding with changed flags.

Run the offline tool tests with Python 3.8 or later. To check the C tests for
undefined behavior, use a compiler with UndefinedBehaviorSanitizer support.

```sh
python3 -m unittest discover -s tests -p 'test_*.py'
make clean
make test CFLAGS='-O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined'
```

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

Python 3.8 or later can inventory a local regular file using only the standard
library:

```sh
python3 tools/image_inventory.py local-inputs/image.bin
python3 tools/image_inventory.py --canonical local-inputs/stock.bin
python3 -m unittest discover -s tests -p 'test_*.py'
```

Generic mode prints the byte count, SHA-256, and zero-byte count, FF-byte count,
and Shannon entropy per 4 KiB file page. The last page may be shorter.
Canonical mode includes injector descriptor relationship checks for issue #5.
It requires the recorded stock size and hash before it reports
MPC5565 header candidates. The report lists every matching slot. Actual boot
selection depends on the ECU boot configuration and mapped memory. A mismatch returns an error with no JSON report.
The tool opens the input read-only and prints JSON to standard output. Keep
reports local unless their metadata has been reviewed for sharing.

## Offline CAN captures

Keep private captures outside the checkout or in the ignored
`local-inputs/can/` directory. The inventory accepts timestamped
`candump -L` log lines and normalized CSV:

```sh
python3 tools/can_inventory.py --format candump local-inputs/can/capture.log
python3 tools/can_inventory.py --format csv local-inputs/can/capture.csv
```

The required CSV header is
`timestamp_us,channel,format,id_hex,flags,dlc,data_hex`.
Use monotonic integer microseconds on one capture clock, `standard` or
`extended`, an unprefixed hexadecimal ID, and `data` or `rtr`. Specify DLC
from 0 through 8 and omit payload for remote frames. The candump parser
uses 3-digit standard and 8-digit extended IDs. Classic data and remote
frames are supported. FD and error frames are rejected.

JSON groups by channel, format, ID, and frame type. It reports count,
period bounds and mean, jitter span (maximum minus minimum period), DLC
changes, and a byte-change bitmask. Bit zero represents the first payload
byte. Only positions present in both successive payloads contribute to the
mask. Optional `--expected-period-us` flags gaps exceeding a supplied
reference. A gap alone cannot establish why a frame is absent.
`--timeout-us` measures age at the last timestamp in the capture.

## Open8GMC Studio

Run `py -3 -m tools.studio` on Windows or `python3 -m tools.studio` on Linux
from the repository root with Python 3.8 or newer and Tkinter installed.
Open a schema 1 `.o8cal` file and double-click a value to edit it. Asterisks
mark changes from the loaded or last saved baseline. Use Undo for the last
change and Save As for a local atomic replacement. Studio works with offline
calibration files, with no hardware connection or dashboard in this version.

## Optional VLE object probes

Set the tool directory and ABI arguments for a locally installed candidate
compiler. The example is a soft-float ABI probe, subject to confirmation
against the selected compiler release.

```sh
make qualify-vle VLE_TOOL_DIR=/path/to/bin VLE_ABI_ARGS="--abi-flag=-mabi=eabi --abi-flag=-msoft-float"
```

On Windows with Python and the candidate tools installed:

```powershell
py -3 tools/vle_qualify.py --tool-dir "C:\toolchain\bin" --abi-flag=-mabi=eabi --abi-flag=-msoft-float
```

Use `--prefix` or `VLE_PREFIX` if the installed tool names differ.
The output directory defaults to `build/vle-probes` and contains only
relocatable objects and a manifest. Missing tools and unsupported target
flags fail explicitly. Inspect the recorded relocations, disassembly,
calling convention, stack and small-data usage, and runtime helper
dependencies before accepting the ABI or multilib.

The probe requires explicit embedded EABI and either soft float or SPE hard
float with a single explicit GPR-float width. Select only flags documented
for the installed release. GCC must resolve the same assembler file as the
selected tool prefix. Each nonempty executable ELF section must carry the
VLE flag and decode completely. The manifest records SHA-256 hashes for the
tools and generated objects as well as inputs. An actual compiler run and
manual ABI review remain part of qualification.

## Offline HIL records

Run `python3 -m tools.hil examples/hil/record.json examples/hil/trace.json`
to grade a synthetic timing record. The [fixture contract](docs/HIL.md)
defines the stage checks, evidence fields and uncertainty rule. The tool
has no hardware interface.
