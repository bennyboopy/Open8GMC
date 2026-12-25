"""Headless Studio document operations using the shared calibration codec."""

import os
from pathlib import Path
import re
import tempfile

from tools.calibration import Document, HEADER, MAX_PAYLOAD, SCHEMA, decode, encode, validate

NUMBER = re.compile(r"[+-]?(?P<significand>[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[Ee][+-]?[0-9]+)?")


def parameter_for(identifier):
    if type(identifier) is not int or identifier not in SCHEMA:
        raise ValueError("unknown parameter ID")
    return SCHEMA[identifier]


def parse_cell(text):
    match = NUMBER.fullmatch(text.strip()) if isinstance(text, str) else None
    if not match:
        raise ValueError("enter a decimal number")
    value = float(match[0])
    if value == 0 and any(digit in "123456789" for digit in match["significand"]):
        raise ValueError("nonzero value is too small for binary64")
    return value


class Editor:
    def __init__(self):
        self.document = None
        self.baseline = None
        self.previous = None

    @property
    def dirty(self):
        return self.document != self.baseline

    def open(self, path):
        with Path(path).open("rb") as source:
            candidate = decode(source.read(HEADER.size + MAX_PAYLOAD + 1))
        self.document = self.baseline = candidate
        self.previous = None

    def edit(self, identifier, index, text):
        parameter_for(identifier)
        values = self.document.values.copy()
        cells = list(values[identifier])
        if type(index) is not int or not 0 <= index < len(cells):
            raise ValueError("cell out of range")
        cells[index] = parse_cell(text)
        values[identifier] = tuple(cells)
        candidate = Document(self.document.generation, values)
        validate(candidate)
        if candidate != self.document:
            self.previous, self.document = self.document, candidate

    def undo(self):
        if self.previous is not None:
            self.document, self.previous = self.previous, None

    def changed(self, identifier):
        parameter_for(identifier)
        old = self.baseline.values[identifier]
        new = self.document.values[identifier]
        return {index for index, (before, after) in enumerate(zip(old, new)) if before != after}

    def grid(self, identifier):
        parameter = parameter_for(identifier)
        values = self.document.values[identifier]
        if len(parameter.shape) == 2:
            row_axis, column_axis = parameter.axes
            cols = self.document.values[column_axis]
            rows = self.document.values[row_axis]
            return cols, rows, [values[i:i + len(cols)] for i in range(0, len(values), len(cols))]
        return (), (), [values]

    def save_as(self, path):
        data = encode(self.document)
        path = Path(path)
        temporary = None
        try:
            with tempfile.NamedTemporaryFile(dir=path.parent, prefix=".o8cal-", delete=False) as stream:
                temporary = Path(stream.name)
                stream.write(data)
                stream.flush()
                os.fsync(stream.fileno())
            os.replace(temporary, path)
        finally:
            if temporary is not None and temporary.exists():
                temporary.unlink()
        self.baseline = self.document
        self.previous = None
