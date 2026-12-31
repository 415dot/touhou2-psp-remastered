"""Decodes what happens in a stage: its layout, enemies and dialogue."""

import struct
from collections import namedtuple

from . import ConvertError
from .images import MAP_SECTIONS

TEMPLATE_SIZE = 28
COLUMNS = 48
NO_ENEMY = 0xFF
SCRIPT_END = 0xFF
SCRIPT_REUSED = 0xFE
DIALOGUE_LINE = 40

# order: map sections from the start of the stage to the end
# templates: (28 bytes of fields, script) for each kind of enemy
# waves: (progress, 48 template numbers by column) in order of appearance
Layout = namedtuple("Layout", "order templates waves")


def read_dt1(data):
    try:
        return _read_dt1(data)
    except (struct.error, IndexError, ValueError):
        raise ConvertError("A stage layout file is cut short.") from None


def _read_dt1(data):
    size, _, length = struct.unpack_from("<3H", data)
    if size != len(data) - 4 or length > 320 or 6 + length > len(data):
        raise ConvertError("A stage layout file has the wrong format.")
    position = 6 + length
    order = data[6:position]
    if any(section >= MAP_SECTIONS for section in order):
        raise ConvertError("A stage layout uses a map section that does not exist.")

    count = struct.unpack_from("<H", data, position)[0]
    position += 2
    templates = []
    for _ in range(count):
        fields = data[position:position + TEMPLATE_SIZE]
        position += TEMPLATE_SIZE
        if data[position] == SCRIPT_REUSED:
            script = templates[data[position + 1]][1]
            position += 3
        else:
            end = data.index(SCRIPT_END, position + 1)
            script = data[position:end]
            position = end + 1
        templates.append((fields, script))

    count = struct.unpack_from("<H", data, position)[0]
    position += 2
    # Stage 4 announces 270 waves, but its file ends after 266. The original reads
    # the others from unrelated memory.
    complete = (len(data) - position) // (2 + COLUMNS)
    if count - complete > 4:
        raise ConvertError("A stage layout file is cut short.")
    count = min(count, complete)
    waves = []
    for _ in range(count):
        progress = struct.unpack_from("<H", data, position)[0]
        columns = data[position + 2:position + 2 + COLUMNS]
        if len(columns) != COLUMNS or any(
            c != NO_ENEMY and c >= len(templates) for c in columns
        ):
            raise ConvertError("A stage uses an enemy that does not exist.")
        waves.append((progress, columns))
        position += 2 + COLUMNS
    if position != len(data):
        raise ConvertError("A stage layout file has the wrong size.")
    return Layout(order, templates, waves)


def read_dialogue(data):
    """Returns the lines, two for each box. Bytes after the last one are unused."""
    return [
        data[i:i + DIALOGUE_LINE].split(b"\0")[0].rstrip(b"\r\n")
        for i in range(0, len(data) - DIALOGUE_LINE + 1, DIALOGUE_LINE)
    ]
