import json
from pathlib import Path
import tempfile
import unittest

from tools.vle_qualify import qualify, verify_object

HEADER = """Class: ELF32
Data: 2's complement, big endian
Type: REL (Relocatable file)
Machine: PowerPC
  [ 1] .text PROGBITS 00000000 000034 00000c 00 AXv 0 0 1
"""


class VleQualificationTests(unittest.TestCase):
    def test_requires_vle_and_target_elf(self):
        verify_object(HEADER, "0: 44 00 se_nop")
        for broken in (HEADER.replace("AXv", "AX"), HEADER.replace("ELF32", "ELF64"),
                       HEADER.replace("big endian", "little endian"),
                       HEADER.replace("PowerPC", "X86-64")):
            with self.assertRaises(ValueError):
                verify_object(broken, "0: 44 00 se_nop")
        with self.assertRaises(ValueError):
            verify_object(HEADER, "0: 4e 80 00 20 blr")

    def test_missing_tools_write_incomplete_manifest(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            with self.assertRaisesRegex(ValueError, "missing tool"):
                qualify(root / "missing", "powerpc-eabivle-", ["-msoft-float"], root / "output")
            manifest = json.loads((root / "output/manifest.json").read_text())
            self.assertEqual(manifest["status"], "incomplete")
            self.assertEqual(manifest["commands"], [])
