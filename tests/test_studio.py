from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from test_calibration import fixture
from tools.calibration import decode, encode
from tools.studio.editor import Editor


class StudioTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name) / "original.o8cal"
        self.path.write_bytes(encode(fixture()))
        self.editor = Editor()
        self.editor.open(self.path)

    def test_schema_grid_change_undo_and_roundtrip(self):
        self.assertEqual(self.editor.grid(4), ((1000, 2000, 3000), (0, 1), [(-5, 0, 5), (-2, 4, 6)]))
        self.editor.edit(4, 1, "-1.5")
        self.assertTrue(self.editor.dirty)
        self.assertEqual(self.editor.changed(4), {1})
        self.editor.undo()
        self.assertFalse(self.editor.dirty)
        self.editor.edit(1, 0, "0.02")
        saved = self.path.with_name("saved.o8cal")
        self.editor.save_as(saved)
        self.assertEqual(decode(saved.read_bytes()).values[1], (0.02,))
        self.assertFalse(self.editor.dirty)
        self.assertEqual(self.path.read_bytes(), encode(fixture()))

    def test_invalid_edit_open_and_atomic_replacement_failure(self):
        self.editor.edit(4, 1, "-1.5")
        for text in ("nan", "1_2", "1000"):
            with self.assertRaises(ValueError):
                self.editor.edit(4, 1, text)
        bad = self.path.with_name("invalid.o8cal")
        bad.write_bytes(b"bad")
        with self.assertRaises(ValueError):
            self.editor.open(bad)
        with patch("tools.studio.editor.os.replace", side_effect=OSError("injected write failure")):
            with self.assertRaises(OSError):
                self.editor.save_as(self.path)
        self.assertTrue(self.editor.dirty)
        self.assertEqual(self.editor.changed(4), {1})
        self.assertEqual(self.path.read_bytes(), encode(fixture()))
        self.assertEqual(list(self.path.parent.glob(".o8cal-*")), [])
