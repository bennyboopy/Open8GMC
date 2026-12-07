"""Mock application inputs independent of CAN encoding or capture IDs."""

from dataclasses import dataclass
from enum import Enum
from math import isfinite
from typing import Optional, Union


class Signal(Enum):
    ENGINE_SPEED_RPM = "engine_speed_rpm"
    MAP_ABSOLUTE_PA = "map_absolute_pa"
    THROTTLE_PERCENT = "throttle_percent"
    COOLANT_C = "coolant_c"
    STATIC_TORQUE_NM = "static_torque_nm"
    TRANSMISSION_C = "transmission_c"
    GEAR = "gear"
    TORQUE_REQUEST_NM = "torque_request_nm"


@dataclass(frozen=True)
class Sample:
    value: Union[float, str]
    timestamp_us: int
    valid: bool


class MockInputs:
    """One monotonic clock in microseconds. Reset the fixture after a clock reset."""

    def __init__(self):
        self._samples = {}

    def supply(self, signal: Signal, sample: Sample):
        previous = self._samples.get(signal)
        if sample.timestamp_us < 0 or (previous and sample.timestamp_us < previous.timestamp_us):
            raise ValueError("sample timestamp regression")
        if signal is Signal.GEAR:
            value_valid = isinstance(sample.value, str) and bool(sample.value.strip())
        else:
            value_valid = isinstance(sample.value, (int, float)) and isfinite(sample.value)
        if sample.valid and not value_valid:
            raise ValueError("invalid signal value")
        self._samples[signal] = sample

    def read(self, signal: Signal, now_us: int, max_age_us: int) -> Optional[Sample]:
        sample = self._samples.get(signal)
        if sample and sample.valid and 0 <= now_us - sample.timestamp_us <= max_age_us:
            return sample
        return None
