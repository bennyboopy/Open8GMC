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

    def __post_init__(self):
        if not microseconds(self.timestamp_us) or type(self.valid) is not bool:
            raise ValueError("invalid sample timestamp or validity")


def microseconds(value):
    return type(value) is int and 0 <= value < 2**64


def plausible(signal, value):
    """Check normalized host units and domains. Vehicle plausibility is separate."""
    if signal is Signal.GEAR:
        return isinstance(value, str) and value in {"P", "R", "N", "D"}
    try:
        if type(value) not in (int, float) or not isfinite(value):
            return False
    except OverflowError:
        return False
    if signal is Signal.ENGINE_SPEED_RPM:
        return value >= 0
    if signal is Signal.MAP_ABSOLUTE_PA:
        return value > 0
    if signal is Signal.THROTTLE_PERCENT:
        return 0 <= value <= 100
    if signal in (Signal.COOLANT_C, Signal.TRANSMISSION_C):
        return value >= -273.15
    return True


class MockInputs:
    """One monotonic clock in microseconds. Reset the fixture after a clock reset."""

    def __init__(self):
        self._samples = {}

    def supply(self, signal: Signal, sample: Sample):
        if not isinstance(signal, Signal):
            raise ValueError("unknown signal")
        if not isinstance(sample, Sample):
            raise ValueError("expected a validated application sample")
        previous = self._samples.get(signal)
        if previous and sample.timestamp_us < previous.timestamp_us:
            raise ValueError("sample timestamp regression")
        if sample.valid and not plausible(signal, sample.value):
            raise ValueError("implausible normalized signal value")
        self._samples[signal] = sample

    def read(self, signal: Signal, now_us: int, max_age_us: int) -> Optional[Sample]:
        if not microseconds(now_us) or not microseconds(max_age_us):
            raise ValueError("invalid read time or maximum age")
        sample = self._samples.get(signal)
        if sample and sample.valid and 0 <= now_us - sample.timestamp_us <= max_age_us:
            return sample
        return None
