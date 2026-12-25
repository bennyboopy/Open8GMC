"""Shared identities and offline evidence grades. No grade grants permission."""

from dataclasses import dataclass
from enum import Enum
import re


class Verdict(str, Enum):
    PASS = "pass"
    FAIL = "fail"
    INCONCLUSIVE = "inconclusive"


def is_sha256(value):
    return type(value) is str and re.fullmatch(r"[0-9a-f]{64}", value) is not None


@dataclass(frozen=True)
class Revisions:
    firmware_sha256: str
    config_sha256: str
    fixture_sha256: str

    def __post_init__(self):
        if not all(is_sha256(value) for value in (
                self.firmware_sha256, self.config_sha256, self.fixture_sha256)):
            raise ValueError("expected lowercase SHA-256 revision IDs")
