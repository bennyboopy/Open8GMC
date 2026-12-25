"""Summarize offline Classic CAN captures. Uses only the Python standard library."""

import argparse
import csv
from dataclasses import dataclass, field
import json
from pathlib import Path
import re

CSV_HEADER = ("timestamp_us", "channel", "format", "id_hex", "flags", "dlc", "data_hex")
CHANNEL = re.compile(r"[A-Za-z0-9_.:-]+")
HEX = re.compile(r"[0-9A-Fa-f]+")
CANDUMP = re.compile(r"\(([0-9]+)(?:\.([0-9]{1,6}))?\)\s+(\S+)\s+(\S+)")
REMOTE = re.compile(r"R([0-8])?")


@dataclass(frozen=True)
class Frame:
    timestamp_us: int
    channel: str
    format: str
    identifier: int
    flags: str
    dlc: int
    data: bytes

    def __post_init__(self):
        limits = {"standard": 0x7FF, "extended": 0x1FFFFFFF}
        if (type(self.timestamp_us) is not int or type(self.identifier) is not int
                or type(self.dlc) is not int or not isinstance(self.data, bytes)
                or not isinstance(self.channel, str) or not isinstance(self.format, str)):
            raise ValueError("invalid Classic CAN field type")
        if self.format not in limits or not 0 <= self.identifier <= limits[self.format]:
            raise ValueError("invalid format or identifier")
        if not 0 <= self.timestamp_us < 2**64 or not CHANNEL.fullmatch(self.channel):
            raise ValueError("invalid timestamp or channel")
        if self.flags not in ("data", "rtr") or not 0 <= self.dlc <= 8:
            raise ValueError("invalid flags or DLC")
        if len(self.data) != (self.dlc if self.flags == "data" else 0):
            raise ValueError("payload length does not match frame type and DLC")


def decimal(value):
    if not re.fullmatch(r"[0-9]+", value):
        raise ValueError("expected unsigned decimal integer")
    return int(value)


def payload(value):
    if value and (not HEX.fullmatch(value) or len(value) % 2):
        raise ValueError("invalid hexadecimal payload")
    return bytes.fromhex(value)


def csv_frame(row):
    if len(row) != len(CSV_HEADER):
        raise ValueError("wrong column count")
    timestamp, channel, format_, identifier, flags, dlc, data = row
    if not HEX.fullmatch(identifier):
        raise ValueError("invalid hexadecimal identifier")
    return Frame(decimal(timestamp), channel, format_, int(identifier, 16),
                 flags, decimal(dlc), payload(data))


def candump_frame(line):
    match = CANDUMP.fullmatch(line.strip())
    if not match:
        raise ValueError("expected candump timestamp, channel and frame")
    seconds, fraction, channel, token = match.groups()
    identifier, separator, data = token.partition("#")
    if not separator or len(identifier) not in (3, 8) or not HEX.fullmatch(identifier):
        raise ValueError("expected 3-digit standard or 8-digit extended identifier")
    timestamp = decimal(seconds) * 1000000 + int((fraction or "").ljust(6, "0"))
    format_ = "standard" if len(identifier) == 3 else "extended"
    remote = REMOTE.fullmatch(data)
    if remote:
        return Frame(timestamp, channel, format_, int(identifier, 16),
                     "rtr", int(remote[1] or "0"), b"")
    data = payload(data)
    return Frame(timestamp, channel, format_, int(identifier, 16), "data", len(data), data)


def read_capture(stream, format_):
    if format_ == "csv":
        rows = csv.reader(stream, strict=True)
        if next(rows, None) != list(CSV_HEADER):
            raise ValueError("line 1: unexpected CSV header")
        parse = csv_frame
        start = 2
    elif format_ == "candump":
        rows, parse, start = stream, candump_frame, 1
    else:
        raise ValueError("unsupported capture format")
    previous = None
    for line, row in enumerate(rows, start):
        try:
            frame = parse(row)
            if previous is not None and frame.timestamp_us < previous:
                raise ValueError("timestamp regression")
        except ValueError as error:
            raise ValueError(f"line {line}: {error}") from error
        previous = frame.timestamp_us
        yield frame


@dataclass
class Series:
    count: int = 0
    first_us: int = 0
    last_us: int = 0
    min_period_us: int = 0
    max_period_us: int = 0
    dlcs: set = field(default_factory=set)
    dlc_changes: int = 0
    previous_dlc: int = 0
    previous_data: bytes = b""
    byte_change_mask: int = 0

    def add(self, frame):
        if self.count:
            period = frame.timestamp_us - self.last_us
            self.min_period_us = min(self.min_period_us, period) if self.count > 1 else period
            self.max_period_us = max(self.max_period_us, period)
            self.dlc_changes += frame.dlc != self.previous_dlc
            for index, (before, after) in enumerate(zip(self.previous_data, frame.data)):
                if before != after:
                    self.byte_change_mask |= 1 << index
        else:
            self.first_us = frame.timestamp_us
        self.count += 1
        self.last_us = frame.timestamp_us
        self.previous_dlc = frame.dlc
        self.previous_data = frame.data
        self.dlcs.add(frame.dlc)

    def report(self, end_us, expected_period_us, timeout_us):
        return {
            "count": self.count,
            "mean_period_us": (self.last_us - self.first_us) / (self.count - 1)
            if self.count > 1 else None,
            "min_period_us": self.min_period_us if self.count > 1 else None,
            "max_period_us": self.max_period_us if self.count > 1 else None,
            "jitter_span_us": self.max_period_us - self.min_period_us if self.count > 1 else None,
            "gap_exceeds_expected_period": self.max_period_us > expected_period_us
            if self.count > 1 and expected_period_us is not None else None,
            "age_us": end_us - self.last_us,
            "timed_out": end_us - self.last_us > timeout_us if timeout_us is not None else None,
            "dlcs": sorted(self.dlcs),
            "dlc_changes": self.dlc_changes,
            "byte_change_mask": self.byte_change_mask,
            "classification": "unclassified",
        }


def inventory(frames, expected_period_us=None, timeout_us=None):
    for duration in (expected_period_us, timeout_us):
        if duration is not None and (type(duration) is not int or not 0 <= duration < 2**64):
            raise ValueError("invalid capture duration")
    series = {}
    end_us = 0
    for frame in frames:
        if not isinstance(frame, Frame):
            raise ValueError("expected a validated Classic CAN frame")
        if frame.timestamp_us < end_us:
            raise ValueError("timestamp regression")
        key = (frame.channel, frame.format, frame.identifier, frame.flags)
        if key not in series:
            series[key] = Series()
        series[key].add(frame)
        end_us = frame.timestamp_us
    return [
        dict(channel=channel, format=format_, identifier=identifier, flags=flags,
             **stats.report(end_us, expected_period_us, timeout_us))
        for (channel, format_, identifier, flags), stats in sorted(series.items())
    ]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--format", choices=("csv", "candump"), required=True)
    parser.add_argument("--expected-period-us", type=decimal)
    parser.add_argument("--timeout-us", type=decimal)
    args = parser.parse_args()
    try:
        with args.capture.open(encoding="utf-8", newline="") as stream:
            report = inventory(read_capture(stream, args.format),
                               args.expected_period_us, args.timeout_us)
        print(json.dumps(report, indent=2))
    except (OSError, ValueError, csv.Error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
