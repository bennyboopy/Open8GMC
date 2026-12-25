import struct
import unittest
from zlib import crc32

from tools.calibration import (Document, HEADER, MARKER, MAX_GENERATION, MAX_PAYLOAD,
                               MockStorage, RECORD, decode, encode)


def fixture(generation=1):
    return Document(generation, {
        1: (0.01,), 2: (1000, 2000, 3000), 3: (0, 1),
        4: (-5, 0, 5, -2, 4, 6), 5: (0.3,) * 6, 6: (2,), 7: (-10,), 8: (10,),
    })


def change_payload(image, payload):
    fields = list(HEADER.unpack_from(image))
    fields[5:7] = [len(payload), crc32(payload)]
    header = HEADER.pack(*fields)
    return header[:-4] + struct.pack("<I", crc32(header[:-4])) + payload


def single_bit_errors(data):
    for index in range(len(data)):
        for bit in range(8):
            damaged = bytearray(data)
            damaged[index] ^= 1 << bit
            yield bytes(damaged)


class CalibrationTests(unittest.TestCase):
    def test_parameter_ids_are_integers_even_when_keys_compare_equal(self):
        for substitute in (True, 1.0):
            values = dict(fixture().values)
            values[substitute] = values.pop(1)
            with self.subTest(key=substitute), self.assertRaises(ValueError):
                encode(Document(1, values))

    def test_roundtrip_crc_and_byte_order(self):
        self.assertEqual(crc32(b"123456789"), 0xCBF43926)
        image = encode(fixture(0x0102030405060708))
        self.assertEqual(image[:20], bytes.fromhex("4f38434c01002000010000000807060504030201"))
        self.assertEqual(encode(decode(image)), image)

    def test_rejects_header_payload_and_invalid_parameters(self):
        image = encode(fixture())
        payload = image[HEADER.size:]
        for broken in (b"", image[:-1], image + b"x", image[:4] + b"\x02" + image[5:],
                       image[:20] + b"\xff" * 4 + image[24:],
                       change_payload(image, payload[:12] + payload),
                       change_payload(image, payload[12:]),
                       change_payload(image, payload + b"x"),
                       change_payload(image, b"\x01\x00\xff\xff" + payload[4:])):
            with self.subTest(length=len(broken)), self.assertRaises(ValueError):
                decode(broken)
        for identifier, value in ((2, (1, 1, 3)), (1, (float("nan"),)), (8, (-20,))):
            document = Document(1, {**fixture().values, identifier: value})
            with self.assertRaises(ValueError):
                encode(document)

    def test_each_single_bit_error_and_truncation_is_rejected(self):
        image = encode(fixture())
        for damaged in single_bit_errors(image):
            with self.assertRaises(ValueError):
                decode(damaged)
        for index in range(len(image)):
            with self.assertRaises(ValueError):
                decode(image[:index])

    def test_crc_valid_incompatible_headers_and_negative_zero(self):
        image = encode(fixture())
        payload = image[HEADER.size:]
        for field in (1, 3):  # format version, schema
            fields = list(HEADER.unpack_from(image))
            fields[field] += 1
            header = HEADER.pack(*fields)[:-4]
            with self.assertRaisesRegex(ValueError, "unsupported header or schema"):
                decode(header + struct.pack("<I", crc32(header)) + payload)
        offset = payload.index(RECORD.pack(3, 2) + struct.pack("<d", 0.0)) + RECORD.size
        negative_zero = payload[:offset] + struct.pack("<d", -0.0) + payload[offset + 8:]
        with self.assertRaisesRegex(ValueError, "negative zero"):
            decode(change_payload(image, negative_zero))

    def test_storage_budget_and_marker_corruption(self):
        image = encode(fixture())
        self.assertEqual(len(image), 232)
        self.assertEqual(2 * (len(image) + MARKER.size), 496)
        self.assertEqual(2 * (HEADER.size + MAX_PAYLOAD + MARKER.size), 8288)
        storage = MockStorage()
        storage.save(image)
        storage.save(encode(fixture(2)))
        for damaged in single_bit_errors(storage.slots[1].marker):
            storage.slots[1].marker = damaged
            self.assertEqual(storage.select(), (0, fixture()))

    def test_duplicate_slot_alias_preserves_active_copy_on_interruption(self):
        storage = MockStorage()
        storage.save(encode(fixture()))
        storage.slots[1] = storage.slots[0]

        def interrupt(stage):
            if stage == "marker_cleared":
                raise OSError("power loss")

        with self.assertRaises(OSError):
            storage.save(encode(fixture(2)), interrupt)
        self.assertEqual(storage.select(), (0, fixture()))
        self.assertIsNot(storage.slots[0], storage.slots[1])
        storage.save(encode(fixture(2)))
        self.assertEqual(storage.select(), (1, fixture(2)))
        self.assertEqual(storage.slots[0].committed(), fixture())

    def test_interruption_injection_at_every_boundary(self):
        for stage in ("marker_cleared", "image_written", "readback_verified", "marker_published"):
            with self.subTest(stage=stage):
                storage = MockStorage()
                storage.save(encode(fixture()))
                def interrupt(actual):
                    if actual == stage:
                        raise OSError("power loss")
                with self.assertRaises(OSError):
                    storage.save(encode(fixture(2)), interrupt)
                expected = 2 if stage == "marker_published" else 1
                self.assertEqual(storage.select()[1].generation, expected)
                storage.save(encode(fixture(3)))
                self.assertEqual(storage.select()[1].generation, 3)

    def test_snapshot_copies_nested_values(self):
        values = {**fixture().values, 6: [2]}
        document = Document(1, values)
        values[6][0] = 3
        self.assertEqual(document.values[6], (2,))
        with self.assertRaises(TypeError):
            document.values[6] = (3,)

    def test_torn_writes_and_unknown_commit_outcome(self):
        storage = MockStorage()
        storage.save(encode(fixture()))
        next_image = encode(fixture(2))
        for field in ("image", "marker"):
            def interrupt(stage):
                expected = "image_written" if field == "image" else "marker_published"
                if stage == expected:
                    slot = storage.slots[1]
                    value = getattr(slot, field)
                    setattr(slot, field, value[:len(value) // 2])
                    raise OSError("interrupted write")
            with self.assertRaises(OSError):
                storage.save(next_image, interrupt)
            self.assertEqual(storage.select()[1].generation, 1)

        def lost_result(stage):
            if stage == "marker_published":
                raise OSError("lost result")
        with self.assertRaises(OSError):
            storage.save(next_image, lost_result)
        self.assertEqual(storage.select()[1], decode(next_image))
        with self.assertRaisesRegex(ValueError, "did not advance"):
            storage.save(next_image)

    def test_corruption_ambiguity_and_exhaustion(self):
        storage = MockStorage()
        self.assertEqual(storage.select(), (None, None))
        storage.save(encode(fixture()))
        def damage(stage):
            if stage == "image_written":
                storage.slots[1].image = b"torn"
        with self.assertRaisesRegex(ValueError, "readback"):
            storage.save(encode(fixture(2)), damage)
        self.assertEqual(storage.select()[1].generation, 1)
        storage.slots[1] = storage.slots[0]
        self.assertEqual(storage.select()[0], 0)
        alternate = MockStorage()
        document = Document(1, {**fixture().values, 6: (3,)})
        alternate.save(encode(document))
        storage.slots[1] = alternate.slots[0]
        with self.assertRaisesRegex(ValueError, "conflicting"):
            storage.select()
        alternate.save(encode(fixture(MAX_GENERATION)))
        with self.assertRaisesRegex(ValueError, "exhausted"):
            alternate.save(encode(fixture(MAX_GENERATION)))
