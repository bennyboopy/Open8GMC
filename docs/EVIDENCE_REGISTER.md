# Evidence register

| Item | Grade | Provenance and limits |
| --- | --- | --- |
| MM8GMC HW550 intended platform | Project scope | [FW-001](https://github.com/bennyboopy/Open8GMC/issues/1) defines the intended target. Board identity still requires physical evidence. |
| MPC5565 MCU | Hypothesis | [FW-001](https://github.com/bennyboopy/Open8GMC/issues/1) proposes the part. No board marking or independent identification is recorded. |
| GNU PowerPC bare-metal compiler | Candidate | [GCC PowerPC options](https://gcc.gnu.org/onlinedocs/gcc/RS_002f6000-and-PowerPC-Options.html) describe the toolchain family. No cross build or MCU compatibility has been verified. |
| Disable requests, confirmation, and fault latching | Host-tested | `make test` exercises the C implementation against simulated outputs. |
| Physical behavior, target memory, startup, and recovery | Unresolved | No board inspection, original image analysis, or recovery validation is recorded. |

The v0.01 C source, test fixtures, and documentation were authored for Open8GMC
from the requirements in FW-001. The host build imports no third-party source
and uses the compiler's C standard library. The project owner has yet to
designate a repository license. The linked GCC documentation is a reference
and no material from it is redistributed here. Record provenance and license
terms before incorporating external material. Keep proprietary OEM firmware,
EEPROM dumps, VINs, and credentials outside the repository.
