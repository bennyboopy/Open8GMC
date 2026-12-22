# Evidence register

| Item | Grade | Provenance and limits |
| --- | --- | --- |
| MM8GMC HW550 intended platform | Project scope | [FW-001](https://github.com/bennyboopy/Open8GMC/issues/1) defines the intended target. Board identity still requires physical evidence. |
| MPC5565 in MM8GMC HW550 | High confidence, physically unverified | [TinyFlash](https://www.turbolapaka.eu/tinyflash/car-models) lists MPC5565 for the HW550 in the US Fiat 500 MultiAir. [AutoTuner](https://www.autotuner.com/pages/ecu/marelli-8gmc-mpc5565) independently lists the part for the 8GMC family. Specimen markings, package, and mask revision are pending in [RE-001](https://github.com/bennyboopy/Open8GMC/issues/3). |
| MPC5565 capabilities and silicon memory ranges | Manufacturer documented | The [NXP product page](https://www.nxp.com/products/MPC5565), [product brief](https://www.nxp.com/docs/en/product-brief/MPC5565PB.pdf), and [reference manual](https://www.nxp.com/docs/pcn_attachments/15164_MPC5565RM.pdf) describe the part. OEM partition boundaries and file-offset mappings remain unresolved. |
| GNU PowerPC bare-metal compiler | Candidate | [GCC PowerPC options](https://gcc.gnu.org/onlinedocs/gcc/RS_002f6000-and-PowerPC-Options.html) describe the toolchain family. No cross build or MCU compatibility has been verified. |
| Disable requests, confirmation, and fault latching | Host-tested | `make test` exercises the C implementation against simulated outputs. |
| Physical behavior, target memory, startup, and recovery | Unresolved | No board inspection, original image analysis, or recovery validation is recorded. |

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
