# Evidence register

| Item | Grade | Provenance and limits |
| --- | --- | --- |
| MM8GMC HW550 intended platform | Project scope | [FW-001](https://github.com/bennyboopy/Open8GMC/issues/1) defines the intended target. Board identity still requires physical evidence. |
| MPC5565 in MM8GMC HW550 | High confidence, physically unverified | [TinyFlash](https://www.turbolapaka.eu/tinyflash/car-models) lists MPC5565 for the HW550 in the US Fiat 500 MultiAir. [AutoTuner](https://www.autotuner.com/pages/ecu/marelli-8gmc-mpc5565) independently lists the part for the 8GMC family. Specimen markings, package, and mask revision are pending in [RE-001](https://github.com/bennyboopy/Open8GMC/issues/3). |
| MPC5565 capabilities and silicon memory ranges | Manufacturer documented | The [NXP product page](https://www.nxp.com/products/MPC5565), [product brief](https://www.nxp.com/docs/en/product-brief/MPC5565PB.pdf), and [reference manual](https://www.nxp.com/docs/pcn_attachments/15164_MPC5565RM.pdf) describe the part. OEM partition boundaries and file-offset mappings remain unresolved. |
| GNU PowerPC bare-metal compiler | Candidate | [GCC PowerPC options](https://gcc.gnu.org/onlinedocs/gcc/RS_002f6000-and-PowerPC-Options.html) describe the toolchain family. No cross build or MCU compatibility has been verified. |
| Disable requests, confirmation, and fault latching | Host-tested | `make test` exercises the C implementation against simulated outputs. |
| Physical behavior, target memory, startup, and recovery | Unresolved | The offline observations below do not verify board behavior, physical memory mapping or recovery. |

The v0.01 C source, test fixtures, and documentation were authored for Open8GMC
from the requirements in FW-001. The host build imports no third-party source
and uses the compiler's C standard library. The project owner has yet to
designate a repository license. The linked vendor documentation and
compatibility listings are references. The repository summarizes findings and
contains no copies of those publications. Record provenance and license
terms before incorporating external material. Keep proprietary OEM firmware,
EEPROM dumps, VINs, and credentials outside the repository.

## QA-001

The [QA-001 static review](https://github.com/bennyboopy/Open8GMC/pull/2#pullrequestreview-6208226180)
identified three host test cases. The mock tests now check the exact reported
fault mask after successful disable, failed disable while a mock output is
enabled, and reinitialization clearing latched fault history. The public HAL
header defines the scope of backend confirmation. The default GCC 14.2 build
and the GCC UndefinedBehaviorSanitizer build both passed. Physical isolation
and target behavior remain unverified.

## RE-002/003

| Item | Grade | Provenance and limits |
| --- | --- | --- |
| Canonical stock identity | Locally verified | [RE-002/003](https://github.com/bennyboopy/Open8GMC/issues/4) records a 2 MiB file with SHA-256 `5539154b80049ac1b288bcb9f6d00299304cb7c2ca2650397fb864a2fafef0bb`. Stage1 and the alternate bench read are recorded as distinct. The locally supplied image matched the recorded size and SHA-256. |
| Stock layout and startup anchors | Recovered project record | The issue attributes the findings to the MarelliCal knowledge base dated 2026-09-21 and textbook evidence E-FW-001–005. See the [textbook](TEXTBOOK.md#stock-image-and-startup-evidence) for the reported anchors. Local inspection verified the reported header fields. The remaining historical anchors and startup behavior still require verification. |
| Internal boot header format | Manufacturer documented | [MPC5565 reference manual](https://www.nxp.com/docs/pcn_attachments/15164_MPC5565RM.pdf), section 4.4.3.5 and section 15.3.2.1.1, documents the boot identifier, VLE flag, candidate silicon addresses, and reset-vector field. |
| Canonical boot header | Locally verified fields | A single candidate was found at file offset `0x4000` with the expected RCHW, VLE flag, and encoded entry address. Physical address mapping and boot behavior remain unresolved. |
| Inventory implementation | Synthetic-tested | Python tests cover page statistics, partial pages, header offsets and flags, truncated and off-slot headers, and rejection by size or hash. |
| PowerPC VLE decoding | Synthetic-tested | GNU Binutils 2.44 decoded mixed instruction widths and expected branch targets in a VLE-marked ELF section. The raw binary invocation misdecoded the same bytes. The following row records the separate limited stock trace. |
| Early startup paths | Locally observed under candidate VLE mapping | Static decoding shows early exception register setup, a conditional SRAM store loop and subsequent stack setup. The MMU table requests a 4 KiB identity mapping beyond documented SRAM. Both early paths call a helper that zeroes and locks cache lines across that page before stack setup, supporting a cache-backed workspace hypothesis. Runtime cache behavior remains unverified. See the [textbook](TEXTBOOK.md#stock-image-and-startup-evidence). |

## RE-004/005

| Item | Grade | Provenance and limits |
| --- | --- | --- |
| One 32-channel eTPU engine | Manufacturer documented | The [MPC5565 product brief](https://www.nxp.com/docs/en/product-brief/MPC5565PB.pdf) describes eTPU_A and the absence of eTPU_B. The [historical dual-bank explanation](https://github.com/bennyboopy/Open8GMC/issues/5) is superseded for this part. |
| Descriptor, actuator, and EEPROM anchors | Recovered project record | [RE-004/005](https://github.com/bennyboopy/Open8GMC/issues/5) cites the historical textbook and PASS67. See the [textbook](TEXTBOOK.md#etpu-channel-ownership). Canonical image traces and specimen checks are pending. |
| Exclusive native channel allocation | Host-tested | Tests cover boundary channels, duplicate and conflicting claims, unresolved mappings, and preservation of existing ownership after rejection. |
| RE-005B injector reconciliation | Recovered project record | [Issue reconciliation](https://github.com/bennyboopy/Open8GMC/issues/5#issuecomment-7458112498) records E-INJ-004/016, E-MAIR-017, and the PASS67 table bounds. Descriptor file offsets, SRAM object addresses, and historical number candidates are recorded separately. Native and physical ownership remain unresolved. |
| PASS67 register pairs | Locally verified fields | The canonical image contains the expected address pairs for all 12 reported channels in order. This corroborates the table layout and leaves runtime and physical ownership unresolved. |

## RE-006

| Item | Grade | Provenance and limits |
| --- | --- | --- |
| Pressure sensor mapping | Recovered project record | [RE-006](https://github.com/bennyboopy/Open8GMC/issues/8) cites the MM8GMC textbook v0.16 chapter 6 and master handoff REV7. Historical PCM57/58 measurements to sensor return were 47.2/46.8 kΩ and to reference were 67.2/66.9 kΩ. Powered routing remains unresolved. |
| Pressure calibration and signed difference | Synthetic-tested | Mock inputs exercise independent channels, endpoint and midpoint conversion, electrical validity, saturation, stale or missing samples, ADC limits, and signed pressure difference. The fixture is not a production sensor transfer curve. |

## RE-007

[Issue #9](https://github.com/bennyboopy/Open8GMC/issues/9) cites master
handoff REV7 sections 9 and 45 and textbook chapter 12. The Group-C edge
labels, writer and VVA anchors in the [host model](TEXTBOOK.md#host-multiair-event-model)
are recovered project records. The reported MPC5565MZQ132 marking still
needs original specimen evidence in [RE-001](https://github.com/bennyboopy/Open8GMC/issues/3).
No new physical ownership or hydraulic evidence was obtained.

The original synthetic C fixtures replay an eight-slot wheel, reserve a
mock channel and check all 720,000 start positions at the configured upper
width. Tests also cover lower and upper bounds, conversion overflow, stale
crank and cam evidence, missing or conflicting reservations, generation
mismatch, driver status and firmware faults. These results cover host
arithmetic and inhibition only.

## RE-008

| Item | Grade | Provenance and limits |
| --- | --- | --- |
| Crank and cam geometry | Candidate | [RE-008](https://github.com/bennyboopy/Open8GMC/issues/11) cites Fiat service literature for Hall CKP and firing order 1-3-4-2. The 60-2 hypothesis and actual phase relationship require specimen captures. |
| Trigger replay and synchronization | Synthetic-tested | Host tests cover steady speed, ramp, jitter, extra and missing edges, wrong and absent cam events, stall, reacquisition, and backward timestamps. No target decoder is qualified. |

## RE-009

| Item | Grade | Provenance and limits |
| --- | --- | --- |
| CAN-C/CAN-B and transmission signals | Service literature | [RE-009](https://github.com/bennyboopy/Open8GMC/issues/13) cites Fiat BCM, TCM, and U1404 documentation. Specimen configuration, IDs, layouts, timing and torque semantics remain open. |
| Offline inventory and mock samples | Synthetic-tested | CSV and candump tests cover format and bus separation, remote and data frames, period and jitter, timeout, DLC and byte changes, malformed input, and stale or invalid application samples. No specimen capture was available. |

## RE-010

Synthetic analytical tests cover interpolation, signed spark, fuel
stoichiometry and lambda, differential pressure, fuel cut, invalid inputs,
and infeasible windows. Historical MM8GMC calculation anchors are recorded
in [RE-010](https://github.com/bennyboopy/Open8GMC/issues/14). No production
calibration or specimen validation was available.

## RE-011

The historical ignition-dependent reference and loss anchors are
`0x1CAAF8`, `0x1CA60A`, and `0x1CAAD8`. The six historical RAM labels
represent torque loss quantities. The independent host estimator uses
synthetic tables and analytical tests, including mixed valid and invalid
cells, axis unit mismatches and zero speed. OEM static torque semantics and
specimen flywheel measurements remain open. [RE-011](https://github.com/bennyboopy/Open8GMC/issues/15)

## RE-012

The host supervisor tests scaled and opposed sensors, plausibility faults,
timing, saturation, tracking, reset and driver failure using synthetic inputs.
Integral-only tests check sustained saturation and reversal across both effort
limits without retaining a stale bias.
Historical actuator attribution and APP/TPS behavior are discussed in
[RE-012](https://github.com/bennyboopy/Open8GMC/issues/16). Physical transfer
curves and the bridge identity remain unverified.

## RE-013

The proposed synthetic schema and mock transaction semantics are host-tested
with canonical encoding, CRC check vector, corrupted or truncated images,
invalid parameters, write interruption, conflicting generations and
generation exhaustion. Tests flip each of the 1856 image bits and 128
marker bits individually and interrupt a save after duplicating a mock slot
by reference. No physical flash or EEPROM evidence was used.
[RE-013](https://github.com/bennyboopy/Open8GMC/issues/18)

## RE-014

The headless [Studio](https://github.com/bennyboopy/Open8GMC/issues/19)
tests check cell identity, decimal underflow, undo, explicit storage staging
and atomic replacement failure. They use synthetic documents. Widget
behavior and operating-system support require separate checks.

## RE-016

Probe sources are independently authored. Tests cover missing-tool failure,
ELF validation and VLE recognition. The NXP toolchain remains unavailable in
this runtime, so no compiler-produced ECU object has been accepted.
[RE-016](https://github.com/bennyboopy/Open8GMC/issues/21)

## RE-018

[Issue #29](https://github.com/bennyboopy/Open8GMC/issues/29) records
MPC5565 reference manual chapter 4 and AN2817 sections 4–5 as the
sources for reset and core watchdog behavior. These are manufacturer
references for the candidate MCU. The fitted power controller, oscillator,
reset and enable routes, external supervision and startup handshake still
need specimen evidence.

Host tests use original synthetic task observations. They check startup
and task deadline boundaries, progress, missing or regressing observations,
reset history, clock loss, brownout, independent inhibition, failed disable
and global fault precedence. They make no physical timing claim.

## RE-020

[Issue #31](https://github.com/bennyboopy/Open8GMC/issues/31) supplies the
fixture plan and provisional generator objective. Its NI HIL and fault
insertion references and CANalyst-II mode guide are background sources.
The [fixture schema](HIL.md), implementation and example records were
authored for this project with synthetic timing data. Tests exercise
stage gates, mismatched revisions, timing uncertainty and failed stops.
No instrument calibration, isolation, wiring, real waveform, or physical
HIL stage has been verified.

## RE-005B descriptor references

[Issue #5](https://github.com/bennyboopy/Open8GMC/issues/5) supplied the
descriptor and RAM anchors. Read-only inspection of the private canonical
image confirmed all twenty [field comparisons](TEXTBOOK.md#re-005b-injector-descriptor-cross-check).
The second index formula is an observation from this image. The number
namespace and physical channel ownership remain unknown. The committed
test builds synthetic relationships without importing OEM data.
