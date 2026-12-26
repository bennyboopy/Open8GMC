import io
import unittest

from tools.image_inventory import DESCRIPTOR_END, descriptor_checks, inventory


class DescriptorTests(unittest.TestCase):
    def test_relationships_are_independent(self):
        image = bytearray(DESCRIPTOR_END)
        for index, number in enumerate((24, 23, 19, 18)):
            offset = 0xD22C0 + 40 * index
            image[offset - 16] = number
            for at, value in ((0xD2270 + index * 4, offset),
                              (0x2F570 + number * 4, offset),
                              (offset + 16, offset - 16),
                              (offset + 20, 0x4000A004 + 76 * index)):
                image[at:at + 4] = value.to_bytes(4, "big")
        rows = descriptor_checks(image)
        self.assertEqual(len(rows), 4)
        for row in rows:
            self.assertEqual(sum(v is True for v in row.values()), 5)
        for at, key in ((0xD2270, "ordered_reference_matches"),
                        (0xD22B0, "number_matches"),
                        (0x2F5D0, "indexed_reference_matches"),
                        (0xD22D0, "preceding_record_matches"),
                        (0xD22D4, "ram_reference_matches")):
            changed = image.copy()
            changed[at] ^= 1
            self.assertEqual(descriptor_checks(changed), [dict(rows[0], **{key: False}), *rows[1:]])
        self.assertEqual(descriptor_checks(image[:-1]), [])
        self.assertNotIn("injector_descriptor_checks", inventory(io.BytesIO(image)))
