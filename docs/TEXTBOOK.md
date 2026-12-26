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

## Stock image and startup evidence

RE-002/003 recovered historical notes citing a candidate RCHW of
`0x015A` near file offset `0x4000` and a candidate VLE entry of
`0x734`. The notes also report a code-trace anchor around offset `0xC82C4`,
calibration objects around offsets `0x1C0000`–`0x1EFFFF`, and an
identity/integrity neighborhood around offset `0x1F0000`. Reported
small-data base values are `r13=0x400092B0`, `r14=0x1C8000`,
`r15=0x1D03FC`, and `r16=0x1E02F0`. The bases and candidate entry are
reported values. OEM partition boundaries and the relation between those
values and file offsets remain unresolved. [RE-002/003](https://github.com/bennyboopy/Open8GMC/issues/4)

For MPC5565 internal flash boot, the Boot Assist Module (BAM) checks six
low-address flash blocks for a reset configuration halfword whose low byte
is `0x5A`. The manual lists silicon address `0x0000_4000` as one of those
locations and places the reset vector four bytes after the block start.
The reported `0x015A` would set the VLE flag and leave the BAM watchdog
enable flag clear. Local inspection of the SHA-256-matched 2 MiB image confirmed the reported
halfword at file offset `0x4000` and vector value `0x0000_0734` at file offset
`0x4004`. The inventory found one candidate among the six checked offsets.
The file-to-device mapping and actual boot selection remain unverified. The inventory reports candidate
file offsets and the address encoded in the vector as separate fields.
[MPC5565 reference manual, sections 4.4.3.5 and 15.3.2.1.1](https://www.nxp.com/docs/pcn_attachments/15164_MPC5565RM.pdf)

The e200z6 supports 16- and 32-bit VLE instructions. Debian's PowerPC
GNU Binutils 2.44 (package version 2.44-3) decoded both widths and all three
expected branch targets in a synthetic fixture. Its plain raw binary
disassembly decoded the same bytes as classic instructions despite
`-Mvle`. An ELF section explicitly marked VLE supplied the required
section attribute. [MPC5565 reference manual, section 3.5](https://www.nxp.com/docs/pcn_attachments/15164_MPC5565RM.pdf) ·
[Debian PowerPC Binutils package](https://packages.debian.org/trixie/binutils-powerpc-linux-gnu)

To reproduce the smoke test, assemble these synthetic bytes in a VLE section:

```asm
.section .text.vle,"axv",@progbits
.byte 0x44, 0x00, 0x78, 0x00, 0x00, 0x06, 0xe8, 0xfd, 0x79, 0xff, 0xff, 0xfe
```

```sh
powerpc-linux-gnu-as -a32 -mvle -o vle-smoke.o vle-smoke.s
powerpc-linux-gnu-readelf -SW vle-smoke.o
powerpc-linux-gnu-objdump -d -Mvle --adjust-vma=0x1000 vle-smoke.o
```

The section flags should include `AXv`. Expected output is `se_nop` at
`0x1000`, `e_b 0x1008` at `0x1002`, `se_b 0x1000` at `0x1006`,
and `e_b 0x1006` at `0x1008`. The synthetic load address is arbitrary.
Stock code regions, their addresses, and their VLE attributes still need
evidence before this decoder can be applied to them. This smoke test covers
a subset of VLE instructions and leaves the target compiler unqualified.

Local static analysis of the SHA-256-matched image used a VLE-marked ELF
window with file offsets as disassembly labels. The candidate entry at offset
`0x734` decodes coherently. It calls the helper at offset `0x15F0`, which
programs IVPR and several IVORs. Two early paths converge before the initial
stack setup at offset `0x794`. Both call the helper at offset `0x18CE`,
which conditionally performs repeated 128-byte stores starting at
`0x4000_0000`, consistent with an SRAM ECC initialization pass. The branch
condition, effective address mapping, and execution on the specimen remain
unverified. The early small-data setup at offset `0x18FE` loads
`r13=0x4000_F1C4`. The historical r13 anchor may refer to a different
execution context.

The candidate initial stack pointer is `0x4001_4FF0`, and the startup
sequence includes a RAM test over the apparent range
`[0x4001_4000, 0x4001_5000)`. These exceed the MPC5565 documented main
SRAM limit of `0x4001_3FFF`. Both early paths call the MMU helper at file
offset `0x1D00` before stack setup. That helper loads four MAS words from
file offset `0x1C30` and installs a valid 4 KiB translation with effective
and real page bases both at `0x4001_4000`. Thus the decoded entry describes
an identity mapping for the apparent stack and RAM-test page. The TLB can
describe addresses regardless of whether silicon backs them. Confirm which
entry is active at runtime and what the specimen implements before accepting
a target memory layout.

Both early paths also call the cache helper at file offset `0x1910` before
loading the stack pointer. It updates L1CSR0 (SPR 1010), then applies
`dcbz` and `dcbtls` to 128 successive 32-byte lines starting at
`0x4001_4000`. A separate helper uses the effective page base from TLB
entry 10 to unlock and invalidate lines before the common setup. Taken
together, the decoded cache operations and the later stack and RAM test are
consistent with using locked cache as a 4 KiB startup workspace. Cache
behavior and runtime reachability on the specimen remain unverified.
[MPC5565 reference manual, sections 3.3.1.5 and 3.3.2](https://www.nxp.com/docs/pcn_attachments/15164_MPC5565RM.pdf)

The startup helper at file offset `0x1732` reads and conditionally modifies
the register at the documented FMPLL synthesizer control address. This
supports early clock configuration in the stock path. Oscillator frequency,
resulting clock rates, watchdog setup after BAM, and board driver dependencies
remain open. [MPC5565 reference manual, FMPLL register map](https://www.nxp.com/docs/pcn_attachments/15164_MPC5565RM.pdf)

| Startup question | Verification still required |
| --- | --- |
| Control flow | Check the full header, boot selection order, vector encoding, and file mapping. Decode the first instruction and trace reachable paths from the verified vector. |
| SRAM ECC and stack | Identify where the stock code initializes ECC-backed SRAM and sets the stack pointer. Confirm ordering relative to the first stack use and other SRAM reads. |
| Exceptions | Trace IVPR/IVOR initialization, vector targets, and when exceptions are enabled. |
| Clocks and watchdog | Separate BAM configuration from subsequent stock writes. Confirm board clock sources and watchdog setup or servicing with MCU and board evidence. |
| External drivers | Confirm driver circuitry, reset behavior, and enable dependencies from the board before relying on any software state. |

## eTPU channel ownership

The MPC5565 has one 32-channel eTPU engine, eTPU_A. The historical dual-bank
explanation for overlapping injector and MultiAir labels is superseded
conditional on confirming the MPC5565 in the specimen. Logical event or
object numbers and native channels must each be traced before assigning
ownership. The host model allocates one exclusive owner per native channel
0–31 and rejects unresolved mappings, invalid channels, and duplicate claims.
[MPC5565 product brief, Table 1 and section 2.6.15](https://www.nxp.com/docs/en/product-brief/MPC5565PB.pdf)

The following anchors were recovered from historical project records cited in
[RE-004/005](https://github.com/bennyboopy/Open8GMC/issues/5). A local check of the canonical image confirmed all 12 PASS67 register pairs in
the reported order. Each pair occurs at byte offsets 4 and 8 within the
16-byte record. Descriptor consumers, runtime state, and physical routing
remain unverified.

| Item | Recovered observation |
| --- | --- |
| Injector descriptor file offsets | `0xD22C0`, `0xD22E8`, `0xD2310`, `0xD2338` (stride `0x28`, E-INJ-004/016). |
| Injector CPU SRAM object addresses | `0x4000A004`, `0x4000A050`, `0x4000A09C`, `0x4000A0E8` (stride `0x4C`, E-INJ-004/016). Historical number candidates are 24, 23, 19, and 18. Native output assignments remain unverified. |
| MultiAir Group C | Candidate channels 23–26, pads 137–140, balls F1/E1/E3/D3 (E-MAIR-016/017). |
| PASS67 descriptor inventory | 12 configured descriptors labeled 5, 6, 9, 10, 11, 12, 13, 14, 23, 24, 25, 26. Reported inclusive file range `0x2BBB4`–`0x2BC73` and 16-byte stride. Reported register-address pairs `0xC3FC0400 + 16*n` and four bytes higher, with pad label `n + 114`. Completeness and active ownership are unverified. |
| Electronic throttle control | Objects 10/11, candidate eMIOS 21/22 and pads 200/201. TLE7209-2R is a comparison device. The fitted H-bridge is unidentified. |
| Serial EEPROM | Project history reports an M95128 of 16 KiB. The [BitBox compatibility listing](https://www.bitsoftware.com/bitbox/catalog/89) separately lists a 95128 for the 8GMC family. Specimen markings remain unverified. |

PASS67 includes the overlapping MultiAir Group-C candidates 23 and 24 and
omits injector candidates 18 and 19. This table alone establishes no ownership.
Trace stock descriptor fields through their consumers to the native eTPU
CR/SCR/HSR register addresses, SIU PCR writes, and channel activation paths.
Corroborate any physical output mapping against package pins, PCB routing, and
driver connections. Treat logical IDs, native channels, and physical outputs
as separate identifiers throughout. [RE-005B reconciliation](https://github.com/bennyboopy/Open8GMC/issues/5#issuecomment-7458112498)

### RE-005B injector descriptor cross-check

Under the candidate zero-based file mapping, four consecutive big-endian
words at file offset `0xD2270` reference the four historical descriptor
offsets in order. For each descriptor D the word at D+16 equals D−16,
and D+20 matches the corresponding historical CPU RAM address. The byte
at D−16 gives the candidate numbers 24, 23, 19 and 18 in descriptor order.
For each number n the word at `0x2F570 + 4*n` equals D. This is a fitted
index relationship across four entries. The actual table base, extent,
lookup code and meaning of n remain unverified.

Run the README canonical inventory and inspect `injector_descriptor_checks`.
The twenty comparisons check stored relationships only. No field here
identifies an active eTPU output. The overlap with PASS67 channels 23/24
still requires consumer and activation traces and independent board routing.

## Host pressure acquisition

MAP, TIP, and BARO are independent logical inputs. Host acquisition supplies
a raw ADC count, a monotonic timestamp, and validity for each reading. The
converter uses configured ADC full scale and reference voltage, then
interpolates absolute pressure in pascals between two calibration points.
Electrical limits reject invalid input. Electrically valid readings beyond
the calibration endpoints are marked saturated. Pressure differences require
two fresh, unsaturated readings within the caller's maximum skew. Check
the return value of `open8gmc_pressure_difference` before using the result.
A failed check leaves the previous value untouched. The host
model retains fractional pascals in double precision. A target integer-Pa
interface requires an explicit rounding and overflow policy with boundary
tests before integration. The host requires a single monotonic millisecond
clock without wrap. Future timestamps are rejected, including
after clock resets or wrap. The 250–4750 mV and 20–300 kPa test calibration is
synthetic.

| Logical input | Historical software candidate | Candidate connector |
| --- | --- | --- |
| MAP | Instance 3, ADC7 / AN10 | PCM57 |
| TIP | Instance 1, ADC12 / AN16 | PCM58 |
| BARO | Instance 4, ADC27 / AN33 | Unresolved |

The regulator and front-end measurements, the eQADC configuration, the
sensor transfer curve, and powered routing remain specimen evidence gates.
[RE-006](https://github.com/bennyboopy/Open8GMC/issues/8)

## Host crank and cam replay

The host state machine finds a candidate gap by comparing each interval to
the previous ordinary interval. A second gap with the configured intervening
tooth count establishes a 360-degree crank reference. A configured cam tooth
observed twice, two revolutions apart, establishes 720-degree phase with the
cam-bearing revolution as phase zero. The position API reports the last
crank edge with the caller's reference offset, sample age in microseconds,
and RPM estimated from the previous ordinary tooth period. A 720-degree
angle is available only when cam phase is valid. Each read enforces age
and timeout even if the replay caller has yet to poll. The crank timestamp
and age describe the last crank edge. The phase timestamp records the
latest confirming cam edge, which may arrive later. When a cam edge is
expected, its synthetic deadline is one previous ordinary tooth period
after the configured crank tooth. Reads fail beyond that deadline, even
without a subsequent crank edge, and polling latches sync loss. Firing order is a
validated four-cylinder permutation. Cylinder identity and TDC attribution
remain unavailable pending a verified cylinder reference.

The synthetic decoder uses fixed ratio windows for ordinary and gap intervals.
This bounds the rate of change and jitter the replay accepts. Duplicate,
missing, or extra edges, incorrect cam cadence, and expired or backward
timestamps drop synchronization. Poll with the same monotonic timebase even
when no edge arrives. A timestamp wrap is a loss of synchronization and
requires reacquisition. No physical Fiat configuration is supplied.

Fiat service literature describes a Hall CKP sensor. The RE-008 handoff
reports 58 physical teeth with a unique gap and gives 60-2 as a candidate.
Cam waveform, edge selection, crank reference to TDC, input conditioning,
and cylinder phase need correlated captures on the specimen. The NXP CRANK
and CAM functions are design references. Verify eTPU generation and licensing
before reuse. [RE-008](https://github.com/bennyboopy/Open8GMC/issues/11) ·
[NXP AN3769](https://www.nxp.com/docs/en/application-note/AN3769.pdf)

## Host MultiAir event model

[RE-007](https://github.com/bennyboopy/Open8GMC/issues/9) separates four
quantities. A strategy supplies the desired valve interval for the current
evaluation. A synthetic phase shift produces a hypothetical electrical
window. The simulated driver supplies only a timestamped valid/fault
observation. Independently recorded lift in metres at a given crank angle
describes the hydraulic response. A valid window predicts neither lift nor
actual opening and closing angles. The observation check covers age, phase
domain and finite nonnegative lift. It supplies no physical acceptance limit.

Use an initialized disable-only firmware instance, a replay trigger, and a
zero-initialized resource table. Reserve a **synthetic** mapping once with
`open8gmc_etpu_allocate` and check for `OPEN8GMC_ETPU_ALLOCATED` before
evaluating the scenario. Each call to `open8gmc_multiair_window` checks the
current owner, the supplied configuration and its generation, fresh driver
status and a fresh 720-degree trigger snapshot. Use one monotonic clock in
microseconds. A firmware fault, missing disable confirmation or failed
check invalidates the result and clears the window. The function neither
latches faults nor changes ownership. The replay supervisor handles fault
history. There is no physical channel assignment or cylinder schedule.

Angles use crank millidegrees in `[0, 720000)`. Width is forward distance
from start to end modulo 720000. Equal endpoints are invalid. Width must
lie within inclusive configured bounds strictly between zero and a cycle.
Subtract the configured advance from both endpoints modulo 720000. This
preserves width by construction. The shift is an explicit fixture input
with no OEM transfer function implied.

At constant speed, a span of `a` millidegrees lasts
`a * 500 / (3 * rpm)` microseconds. The inverse is
`duration_us * rpm * 3 / 500` millidegrees. The standalone converters
accept positive spans through one cycle. They use host double precision,
round to the nearest integer with ties up and reject results below one
unit, overflow, nonfinite input and nonpositive speed. The window reports
a relative duration only. It cannot represent acceleration between edges.

### Characterization evidence still needed

The RE-007 handoff attributes Group-C APIs 8–11 to candidate channels 23–26
and reports Function 3 parameter `+0x11` (AID04) as ERTB Match B logical
low and `+0x0D` (AID03) as ERTA Match A logical high. It cites a candidate
writer at `0x265BC–0x2673A`, a VVA surface at `0x1CD986`, interpolation
at `0x8DAB0` and selected state at `0x40002298`. The path from this state
to the two edges remains unresolved. These historical observations establish
neither stage polarity nor a current profile. The single-eTPU correction and
unresolved 23/24 ownership in [RE-005](https://github.com/bennyboopy/Open8GMC/issues/5)
still apply.

Physical validation requires confirmed routing, fitted driver topology,
independent inhibit and a protected, current-limited isolated fixture under
separate review. Establish cylinder identity and crank reference independently.
Correlate OEM logical edges with measured supply and coil voltage, current
and driver status across temperature and speed. Record clock alignment and
uncertainty. Compare electrical timing to independent lift traces across oil
temperature and pressure to quantify hydraulic delay and repeatability.
Check predictions on held-out data before accepting any transfer model.
All physical mappings, limits and response data remain open.

## Passive CAN and automatic transmission interface

The service references cited in RE-009 describe CAN-C at 500 kbit/s, CAN-B
at 50 kbit/s, and the BCM gateway. The Aisin AW60T description lists network
inputs including manifold pressure, throttle position and coolant
temperature, and reports transmission temperature and selector state as
outputs. The U1404 diagnostic procedure describes TCM plausibility monitoring
of static engine torque. Confirm the specimen transmission and network before
applying these service observations. [RE-009 and service references](https://github.com/bennyboopy/Open8GMC/issues/13)

The offline inventory groups traffic by capture channel, identifier format,
identifier, and data or remote flag. Application and diagnostic categories
remain unclassified until corroborated. The mock interface exposes engine
speed, absolute MAP, throttle percentage, coolant temperature, static
torque, transmission temperature and gear, and a torque request. Each
sample includes validity and a monotonic microsecond timestamp. Missing,
invalid, future, and expired samples are unavailable to consumers. The mock
requires a boolean validity flag and unsigned 64-bit integer timestamps and
ages. Classic CAN frames require integer identifiers and DLCs and immutable
payload bytes. Direct callers pass `Frame` instances to `inventory` and
`Sample` instances to `MockInputs.supply` so both paths use the same
constructor checks as the synthetic tests. The mock
also checks basic normalized units and domains, including positive absolute
MAP, nonnegative RPM, throttle percentage, and the synthetic P/R/N/D states.
These checks do not establish vehicle plausibility or wire encoding. The
mock interface has no control or acknowledgement path.

For each proposed signal definition, retain the bus, standard or extended
format and ID, sender and receivers with attribution evidence, multiplexing,
start bit and length, byte order, signedness, units, scale and offset,
period, validity rules, counters and checksums, and the provenance and
confidence of each field. Record the capture conditions and corroborate
candidate signals with independent measurements and held-out traces before
promoting them to a DBC. Passive correlation alone establishes no sender
identity.

Use verified silent/listen-only capture equipment with verified wiring and
existing bus termination preserved. Reference captures cover stationary
key-on/engine-off, idle, warm-up, and controlled no-load RPM. Shift and torque
intervention validation requires a qualified facility and independent
references. Message layouts, torque request semantics, shift handshake, and
target CAN configuration remain open.

## Host fuel and ignition calculations

The synthetic model uses fresh-air filling for a characterized valve
strategy. Air mass per cylinder is `MAP * volume * filling / (287.05 * T)`
using Pa, m³ and K. Fuel mass is air mass divided by lambda times the
stoichiometric mass AFR. The reference fuel flow is scaled by the square
root of the differential pressure ratio using consistent absolute pressures.
The electrical pulse adds calibrated voltage-dependent dead time. For one
pulse per four-stroke cycle, duty is pulse seconds times RPM divided by 120.
Fuel cut reports zero pulse. Nonzero pulses below the characterized minimum,
above the configured duty limit, or outside the pulse window are infeasible.
The calculation preserves the requested pulse for diagnosis and requires
explicit confirmation that filling applies to the supplied valve mode.
Spark lookup returns signed crank degrees with positive meaning BTDC.

The host lookup supports bounded 1D and rectangular 2D tables with strictly
increasing axes, checks all cells before use, and rejects extrapolation.
Spark axes use RPM and load fraction. Dead-time voltage uses volts.
Failed scalar calculations invalidate the output with NaN, and failed fuel
calculations clear the result. Callers must check the return value.
No OEM maps are supplied.
The historical fuel affine conversion, injector characterization, and
spark surfaces remain reference anchors. Measure fresh-air filling,
charge temperature, injector flow and short-pulse response, and actual
combustion limits before integration. [RE-010](https://github.com/bennyboopy/Open8GMC/issues/14)

## Host torque estimation

Per-cycle gross indicated torque is the sum of estimated burned cylinder
fuel mass times lower heating value, reference gross efficiency and calibrated
relative spark efficiency, divided by `4*pi`. The reference surface is specific
to its characterized mixture and valve mode. For nonzero delivery the caller
must provide a valid estimated burned fraction. A complete misfire estimate
contributes zero. Confirmed fuel cut uses zero delivery and requires no
combustion estimate. Missing delivery or required combustion estimates
invalidate the result. The flywheel estimate is gross torque plus signed
pumping torque minus the single calibrated nonnegative friction-and-accessory
loss term. The result is an estimate of flywheel torque. BMEP is `4*pi*T/Vd`, and power is `T*2*pi*rpm/60`.
Negative motoring torque is preserved. A stopped engine has no valid running
estimate. Requests, capability, and vehicle-reported torque remain separate
from this estimate. [RE-011](https://github.com/bennyboopy/Open8GMC/issues/15)

Torque lookup requires axis labels `rpm`, `fraction` and `crank degree`.
Every gross efficiency cell must be in (0, 1], every spark factor in [0, 1],
and every combined loss nonnegative. Validate the entire table because
interpolation can hide out-of-range inputs. A rejected estimate clears its
validity and data.

Validate with dynamometer measurements across RPM, load, valve mode, fuel,
spark and temperatures. Compare flywheel torque with an independent
measurement and correlate decoded OEM reported torque separately. Track
transient inertia and converter effects separately from mean torque.

## Host electronic throttle supervision

The host model normalizes APP1/2 and TPS1/2 independently, including reversed
transfer directions, then checks electrical limits, age, skew, and agreement.
Pedal demand is reported separately from the supplied permitted target.
A bounded slew and PI controller drives a synthetic first-order position
update with anti-windup. Each step limits the proposed PI effort to
`[-1, 1]`. During saturation the stored integral may move toward zero,
but it cannot grow or reverse sign. Loss of a required sample during
tracking, sensor disagreement, tracking error, invalid timestep, driver fault or reset
invalidates simulated effort and requests the firmware safe state. The
latched supervisor has no restart transition. A global firmware fault or
unconfirmed disable takes precedence over simulation readiness and invalidates
effort. Start with zeroed supervisor state and initialized firmware. Call
serially on one monotonic microsecond clock and supply a timestep matching
elapsed time within half a microsecond after the first call.

Disable confirmation describes the backend; spring-rest position and an
independent shutdown path require measurement. Paired inputs can agree
during common reference or ground failures. Historical eMIOS objects
10/11, channels 21/22 and pads 200/201 remain candidate motor attribution.
The fitted bridge is unknown. [RE-012](https://github.com/bennyboopy/Open8GMC/issues/16)

## Host calibration persistence

Version 1 uses a 32-byte little-endian header with O8CL magic, u16 format and
header length, u32 schema ID, u64 generation, u32 payload length, u32 payload
CRC, and u32 header CRC. Header CRC covers the first 28 bytes. Both CRCs use
CRC-32/ISO-HDLC with reflected polynomial `0xEDB88320`, initial and final XOR
`0xFFFFFFFF`, and check value `0xCBF43926` for ASCII `123456789`.
CRC provides accidental integrity checking.

Schema 1 is a synthetic host schema. Its payload contains ascending u16
parameter IDs, u16 element counts, and little-endian binary64 values.
The Python encoder requires integer IDs. Boolean and floating-point keys can
compare equal to integers in Python and are rejected before serialization.
Dimensions and units come from the shared schema. Document values are
immutable snapshots. Tables store the final axis contiguously. All records
are mandatory. The decoder rejects incompatible IDs, order, dimensions and
values. Spark bounds constrain every base-spark cell.

Schema 1 has eight 4-byte record headers and 21 binary64 values. Including
the file header, the image occupies 232 bytes. A 16-byte commit marker
brings the cost to 248 bytes per slot or 496 bytes for two slots. At the
decoder's 4096-byte payload cap the two-slot bound is
`2 * (32 + 4096 + 16) = 8288` bytes. These are serialized sizes. Python
object overhead, staging copies and any target storage geometry are separate.

The mock store clears the inactive marker independently of the committed
copy, writes the validated image, verifies readback and publishes a separate
O8CM marker containing the generation and image CRC. Selection requires
a complete valid image and marker. The highest committed generation wins.
Conflicting equal generations are ambiguous. Exhaustion blocks further
updates. Stage an edited document explicitly against the current committed
generation. Save rechecks advancement, so a staged image
cannot overwrite a newer or equal generation. If the commit result is
unknown, reselect storage before retrying. These are simulated write
boundaries. Activation and target storage geometry remain separate.

Studio uses the shared codec for load, edit validation, and Save As.
The editor requires integer parameter IDs and cell indices. It rejects
nonzero decimal input that would round to zero in binary64. Parse or edit
failure preserves the last validated document and undo history.
Save As validates before writing and flushes a same-directory temporary
file before atomic replacement. The document baseline updates only after
replacement succeeds. Atomic replacement is a host filesystem operation
with platform-specific crash durability. Edits and Save As preserve the file's
generation metadata. Two edited files can therefore share a generation.
They are file revisions and require explicit staging against the mock store's
committed generation before either can be saved to storage.

## Object-only toolchain qualification

The proposed S32 Design Studio Power Architecture toolchain documents
e200z6 VLE support. Compiler support and official MPC55xx device support
are separate. Qualification requires actual candidate objects and review
of compiler and assembler options, emitted instructions, data layout,
floating-point policy, and runtime helpers. The optional probe records
exact commands, tools, source hashes, multilib, symbol and relocation
information, and disassembly. Generic Clang Book E output is insufficient
for VLE. Neither NXP compiler execution nor runtime/ABI qualification has
been completed. [NXP release notes](https://www.nxp.com/docs/en/release-note/S32DS-POWER-v1-2-RN.pdf) ·
[RE-016](https://github.com/bennyboopy/Open8GMC/issues/21)

## Host power, reset and task supervision

[RE-018](https://github.com/bennyboopy/Open8GMC/issues/29) uses one
monotonic microsecond clock per simulation. Initialize the firmware and
then call `open8gmc_supervisor_init` with the start time, a positive startup
budget and a positive deadline for each required task. The host fixture
holds one to eight tasks by index. Each run supplies its own budgets.

Call `open8gmc_supervisor_step` once per tick, starting at or after the
start time. Subsequent ticks must strictly increase. Waiting for startup
is unhealthy without a fault while the startup budget holds. Power, clock,
independent inhibit and firmware checks apply throughout this wait.
Completion must be observed by the inclusive deadline, with a healthy
completion for every task. Losing startup completion later is a fault.

Report each task's latest completion timestamp. From startup completion
onward, the age and the gap between observed completions must each stay
within its deadline. A fresh timestamp after a missed deadline cannot hide
that gap. Observe often enough to meet this contract. The host cannot
detect events omitted between samples. Missing, unhealthy, future, pre-run
and regressing observations fail. The first complete set counts as progress.
Subsequent mock service eligibility requires progress by **every** task
since the last eligible tick. Repeated fresh samples can remain healthy
without earning eligibility. The model performs no watchdog service.

Check `open8gmc_supervisor_healthy` at consumption on the same tick.
This checks live firmware faults and HAL disable confirmation again. Use
`mock_service_eligible` only with that check. Eligibility confers no
output or restart permission. The independent inhibit observation and the
HAL confirmation must both be true. Both are simulated here.

A reset cause describes one new event per observation. Every reset,
including an unknown cause, latches a fault. Repeated events update the
last cause and a saturating count. Clock regression or wrap, brownout,
clock loss, failed inhibit and other faults also latch. The supervisor
reports faults through the firmware disable-only interface. Later ticks
preserve the initiating reasons and record further resets or disable failures.
A successful disable retry leaves the faults latched. A new run requires explicit
initialization of both the firmware and supervisor.

### Physical startup dependencies

The [MPC5565 reference manual, chapter 4](https://www.nxp.com/docs/pcn_attachments/15164_MPC5565RM.pdf)
describes reset sources in SIU_RSR, the active-low RESET input and the
separate RSTOUT output. A software external reset can assert RSTOUT
without resetting the MCU. BOOTCFG and PLLCFG strap interpretation
depends on RSTCFG. [AN2817, sections 4–5](https://www.nxp.com/docs/en/application-note/AN2817.pdf)
describes core watchdog configuration through WTE, timebase dependence
and write-once WRC behavior. The candidate stock header has WTE clear.
Later core configuration and external supervision remain unknown.

[RE-017](https://github.com/bennyboopy/Open8GMC/issues/28) needs independent
physical output isolation through reset and early startup, captured reset
cause, verified clock sources and lock behavior, and qualified watchdog
coverage before relying on software health checks. Confirm the boot
configuration and recovery path and reconcile observed supply, clock and
reset timing with device documentation and errata. No target startup
sequence or watchdog timing follows from these host tests.

## HIL fixture evidence

The [RE-020 fixture contract](HIL.md) separates host orchestration,
hardware timing, protected conditioning and independent measurement.
The offline validator checks stage prerequisites and matches revision-bound
observations against an ordered synthetic CKP/CMP schedule. A timing
interval that crosses the acceptance limit is inconclusive. A failed
isolation check, stale sample, reset or missing edge fails the record.
The 2 µs provisional objective applies only to an unconnected generator.
An offline result carries no physical authorization.
