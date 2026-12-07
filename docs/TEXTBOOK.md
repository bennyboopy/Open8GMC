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
