import json
from pathlib import Path
import tempfile
import unittest

from tools.vle_qualify import qualify, validate_abi, verify_object

HEADER = """Class: ELF32
Data: 2's complement, big endian
Type: REL (Relocatable file)
Machine: PowerPC
  [ 1] .text PROGBITS 00000000 000034 000002 00 AXv 0 0 1
"""


class VleQualificationTests(unittest.TestCase):
    def test_requires_vle_and_target_elf(self):
        verify_object(HEADER, "Disassembly of section .text:\n0: 44 00\tse_nop")
        for broken in (HEADER.replace("AXv", "AX"), HEADER.replace("ELF32", "ELF64"),
                       HEADER.replace("big endian", "little endian"),
                       HEADER.replace("PowerPC", "X86-64")):
            with self.assertRaises(ValueError):
                verify_object(broken, "0: 44 00\tse_nop")
        with self.assertRaises(ValueError):
            verify_object(HEADER, "0: 4e 80 00 20\tblr")

    def test_mixed_or_undecoded_sections_are_rejected(self):
        text = "Disassembly of section .text:\n0: 44 00\tse_nop"
        extra = "  [ 3] .extra PROGBITS 00000000 000036 000004 00 AX 0 0 1\n"
        with self.assertRaisesRegex(ValueError, "missing VLE"):
            verify_object(HEADER + extra, text)
        marked = HEADER + extra.replace("AX ", "AXv ")
        with self.assertRaisesRegex(ValueError, "incomplete disassembly"):
            verify_object(marked, text)
        with self.assertRaisesRegex(ValueError, "undecoded"):
            verify_object(marked, text + "\nDisassembly of section .extra:\n0: ff ff ff ff\t.long 0xffffffff")
        verify_object(marked, text + "\nDisassembly of section .extra:\n0: 78 00 00 00\te_b 0")

    def test_float_abi_policy_rejects_conflicts(self):
        validate_abi(["-mabi=eabi", "-msoft-float"])
        validate_abi(["-mabi=eabi", "-mhard-float", "-mspe", "-mfloat-gprs=double"])
        for flags in (["-msoft-float", "-mspe", "-mno-spe"],
                      ["-mhard-float", "-mspe", "-mfloat-gprs=double", "-mfloat-gprs=no"],
                      ["-mhard-float", "-mspe"]):
            with self.assertRaises(ValueError):
                validate_abi(["-mabi=eabi", *flags])

    def test_missing_tools_write_incomplete_manifest(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            with self.assertRaisesRegex(ValueError, "missing tool"):
                qualify(root / "missing", "powerpc-eabivle-", ["-mabi=eabi", "-msoft-float"], root / "output")
            manifest = json.loads((root / "output/manifest.json").read_text())
            self.assertEqual(manifest["status"], "incomplete")
            self.assertEqual(manifest["commands"], [])
