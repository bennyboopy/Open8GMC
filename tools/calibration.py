"""Versioned Open8GMC host calibration codec and simulated two-slot storage."""

from dataclasses import dataclass
from math import isfinite
import struct
from types import MappingProxyType
from typing import Mapping, NamedTuple
from zlib import crc32

VERSION = 1
SCHEMA_ID = 1
MAX_GENERATION = (1 << 64) - 1
HEADER = struct.Struct("<4sHHIQIII")
RECORD = struct.Struct("<HH")  # Stable parameter ID, binary64 value count.
MARKER = struct.Struct("<4sQI")
MAX_PAYLOAD = 4096


class Parameter(NamedTuple):
    key: str
    unit: str
    minimum: float
    maximum: float
    shape: tuple
    axes: tuple = ()
    increasing: bool = False


# Synthetic host schema. Values and bounds are codec fixtures, never defaults.
SCHEMA = {
    1: Parameter("injector_reference_flow", "kg/s", 1e-9, 1, ()),
    2: Parameter("rpm_axis", "rpm", 1, 100000, (3,), increasing=True),
    3: Parameter("load_axis", "fraction", 0, 1, (2,), increasing=True),
    4: Parameter("base_spark", "crank degree BTDC", -180, 180, (2, 3), (3, 2)),
    5: Parameter("gross_efficiency", "fraction", 1e-9, 1, (2, 3), (3, 2)),
    6: Parameter("throttle_slew", "fraction/s", 1e-9, 100, ()),
    7: Parameter("spark_minimum", "crank degree BTDC", -180, 180, ()),
    8: Parameter("spark_maximum", "crank degree BTDC", -180, 180, ()),
}


@dataclass(frozen=True)
class Document:
    generation: int
    values: Mapping[int, tuple]

    def __post_init__(self):
        object.__setattr__(self, "values", MappingProxyType({
            identifier: tuple(values) for identifier, values in self.values.items()
        }))


def size(parameter):
    count = 1
    for dimension in parameter.shape:
        count *= dimension
    return count


def validate(document):
    if type(document.generation) is not int or not 0 <= document.generation <= MAX_GENERATION:
        raise ValueError("invalid generation")
    if (any(type(identifier) is not int for identifier in document.values)
            or document.values.keys() != SCHEMA.keys()):
        raise ValueError("missing or unknown parameter IDs")
    for identifier, parameter in SCHEMA.items():
        values = document.values[identifier]
        if len(values) != size(parameter):
            raise ValueError(f"{parameter.key}: incorrect dimensions")
        if any(type(value) not in (int, float) or
               not parameter.minimum <= value <= parameter.maximum or not isfinite(value)
               for value in values):
            raise ValueError(f"{parameter.key}: invalid value or out of bounds")
        if parameter.increasing and any(a >= b for a, b in zip(values, values[1:])):
            raise ValueError(f"{parameter.key}: axis must strictly increase")
    low, high = document.values[7][0], document.values[8][0]
    if low > high or any(not low <= point <= high for point in document.values[4]):
        raise ValueError("base spark exceeds configured spark bounds")


def encode(document):
    validate(document)
    payload = bytearray()
    for identifier in SCHEMA:
        values = document.values[identifier]
        payload.extend(RECORD.pack(identifier, len(values)))
        payload.extend(struct.pack(f"<{len(values)}d", *(0.0 if value == 0 else value for value in values)))
    header = HEADER.pack(b"O8CL", VERSION, HEADER.size, SCHEMA_ID,
                         document.generation, len(payload), crc32(payload), 0)
    return header[:-4] + struct.pack("<I", crc32(header[:-4])) + payload


def decode(image):
    if len(image) < HEADER.size:
        raise ValueError("truncated header")
    magic, version, length, schema, generation, payload_size, payload_crc, header_crc = HEADER.unpack_from(image)
    if (magic, version, length, schema) != (b"O8CL", VERSION, HEADER.size, SCHEMA_ID):
        raise ValueError("unsupported header or schema")
    if payload_size > MAX_PAYLOAD or len(image) != length + payload_size:
        raise ValueError("invalid payload length")
    payload = image[length:]
    if crc32(image[:length - 4]) != header_crc or crc32(payload) != payload_crc:
        raise ValueError("integrity check failed")
    values = {}
    offset = 0
    last = 0
    while offset < len(payload):
        if len(payload) - offset < RECORD.size:
            raise ValueError("truncated record")
        identifier, count = RECORD.unpack_from(payload, offset)
        offset += RECORD.size
        if identifier <= last or identifier not in SCHEMA or count != size(SCHEMA[identifier]):
            raise ValueError("unknown, duplicate, unsorted or invalid record")
        end = offset + count * 8
        if end > len(payload):
            raise ValueError("truncated record data")
        values[identifier] = struct.unpack_from(f"<{count}d", payload, offset)
        if any(value == 0 and payload[offset + index * 8 + 7] & 0x80
               for index, value in enumerate(values[identifier])):
            raise ValueError("noncanonical negative zero")
        offset, last = end, identifier
    document = Document(generation, values)
    validate(document)
    return document


@dataclass
class Slot:
    image: bytes = b""
    marker: bytes = b""

    def committed(self):
        try:
            document = decode(self.image)
            if self.marker == MARKER.pack(b"O8CM", document.generation, crc32(self.image)):
                return document
        except ValueError:
            pass
        return None


class MockStorage:
    """Each assignment is one simulated write boundary. No target atomicity claim."""

    def __init__(self):
        self.slots = [Slot(), Slot()]

    def select(self):
        first, second = (slot.committed() for slot in self.slots)
        if first and second and first.generation == second.generation:
            if self.slots[0].image != self.slots[1].image:
                raise ValueError("conflicting committed generations")
            return 0, first
        if first and (not second or first.generation > second.generation):
            return 0, first
        if second:
            return 1, second
        return None, None

    def stage(self, document):
        """Encode an edited file against current committed storage, without saving."""
        validate(document)
        _, current = self.select()
        if current and current.generation == MAX_GENERATION:
            raise ValueError("generation exhausted")
        generation = current.generation + 1 if current else 1
        return encode(Document(generation, document.values))

    def save(self, image, checkpoint=lambda _stage: None):
        image = bytes(image)
        candidate = decode(image)
        index, current = self.select()
        if current and (current.generation == MAX_GENERATION or candidate.generation <= current.generation):
            raise ValueError("generation exhausted or did not advance")
        inactive = 0 if index is None else 1 - index
        # Clear only this marker, even if a fixture duplicated a slot by reference.
        slot = Slot(image=self.slots[inactive].image)
        self.slots[inactive] = slot
        checkpoint("marker_cleared")
        slot.image = image
        checkpoint("image_written")
        if slot.image != image or decode(slot.image) != candidate:
            raise ValueError("readback verification failed")
        checkpoint("readback_verified")
        slot.marker = MARKER.pack(b"O8CM", candidate.generation, crc32(image))
        checkpoint("marker_published")
