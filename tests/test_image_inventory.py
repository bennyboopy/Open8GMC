import hashlib
import io
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from tools import image_inventory


class ImageInventoryTests(unittest.TestCase):
    def test_page_summary_and_partial_page(self):
        page = bytes(range(256)) * 16
        data = page + b"\xff" * 3
        report = image_inventory.inventory(io.BytesIO(data))
        self.assertEqual(report["size_bytes"], len(data))
        self.assertEqual(report["sha256"], hashlib.sha256(data).hexdigest())
        self.assertEqual(report["pages"], [
            dict(file_offset=0, size_bytes=4096, zero_bytes=16, ff_bytes=16,
                 entropy_bits_per_byte=8.0),
            dict(file_offset=4096, size_bytes=3, zero_bytes=0, ff_bytes=3,
                 entropy_bits_per_byte=0.0),
        ])
        self.assertNotIn("candidate_headers", report)

    def test_matching_fixture_reports_only_complete_aligned_headers(self):
        data = bytearray(0x10006)
        data[0x4000:0x4008] = bytes.fromhex("055a000040000100")
        data[0x4010:0x4018] = bytes.fromhex("055a000040000200")
        data[0x10000:0x10002] = bytes.fromhex("015a")
        with patch.object(image_inventory, "CANONICAL_SIZE", len(data)), patch.object(
            image_inventory, "CANONICAL_SHA256", hashlib.sha256(data).hexdigest()
        ):
            report = image_inventory.inventory(io.BytesIO(data), require_canonical=True)
        self.assertEqual(report["candidate_headers"], [{
            "rchw_file_offset": 0x4000,
            "reset_vector_file_offset": 0x4004,
            "encoded_reset_vector_address": 0x40000100,
            "vle_flag": True,
            "watchdog_enable_flag": True,
        }])

    def test_canonical_rejects_same_size_wrong_hash(self):
        data = bytes(image_inventory.CANONICAL_SIZE)
        with self.assertRaisesRegex(ValueError, "canonical image mismatch"):
            image_inventory.inventory(io.BytesIO(data), require_canonical=True)

    def test_cli_rejects_wrong_size_without_publishing_report(self):
        script = Path(__file__).resolve().parents[1] / "tools" / "image_inventory.py"
        with tempfile.TemporaryDirectory() as directory:
            fixture = Path(directory) / "synthetic.bin"
            fixture.write_bytes(bytes.fromhex("015a000000000734"))
            result = subprocess.run(
                [sys.executable, str(script), "--canonical", str(fixture)],
                capture_output=True, text=True, check=False,
            )
        self.assertEqual(result.returncode, 2)
        self.assertEqual(result.stdout, "")
        self.assertIn("canonical image mismatch", result.stderr)
