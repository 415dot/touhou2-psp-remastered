"""Writes TH02.DAT, the single data file the PSP program loads.

All numbers are little-endian. The layout must match port/src/data_file.cpp.

  header    8s magic "TH02PACK", u32 version, u32 entry count
  entries   16s name, u32 offset, u32 size       (offsets are multiples of 64)

A picture entry holds:
  u16 width, u16 height, 60 bytes of padding
  16 u32 colours, 0xAABBGGRR
  left piece, then right piece: 4-bit texture data in the PSP's swizzled order

A PSP texture is at most 512 pixels wide, so a 640-pixel picture is split into two
352-pixel pieces. They overlap by 64 pixels in the middle, which keeps smooth
scaling from showing a seam.

A sheet entry holds equally sized sprites or tiles, laid out in rows:
  u16 cell width, cell height, cell count, columns, 56 bytes of padding
  4-bit texture data, 256 pixels wide, in swizzled order

A map entry holds:
  16 u32 colours, used by everything on screen during the stage
  16 map sections of 8 rows with 24 tile numbers each
  u32 length, then 320 bytes: the order of the sections, unused bytes are 0

An enemies entry holds:
  u32 template count, u32 wave count
  48 templates: 28 bytes as in the game's file, then a script of up to 64 bytes
  320 waves: u16 progress, 48 template numbers by column (255 is empty), u16 0

A text entry holds lines of 40 bytes, each ending with at least one 0:
  the stage's title, the titles of its two songs, 64 dialogue boxes of two lines.
  A second line that starts with "@" introduces the speaker

The songs of the stages, "song0.stage", "song0.boss" and so on, follow all other
entries, stage by stage. The PSP program only keeps those of one stage in memory.

A song or sound effect holds:
  u32 samples per second, u32 sample count
  i32 the sample to go on with after the last one, or -1 to stop
  u32 channels: 1, or 2 for stereo, where left and right blocks alternate
  blocks of 1024 samples in 516 bytes each, see adpcm.py
"""

import struct

import unicodedata

from . import ConvertError
from .images import MAP_SECTIONS, Picture, sheet

MAGIC = b"TH02PACK"
VERSION = 11
ALIGNMENT = 64
SCREEN_W, SCREEN_H = 640, 400
PIECE_W = 352
SHEET_W = 256
STAGE_LENGTH_MAX = 320
TEMPLATES_MAX, SCRIPT_MAX, WAVES_MAX = 48, 64, 320
LINE_SIZE = 40
DIALOGUE_BOXES = 64
END_BAD_LINES, END_GOOD_LINES, END_VERDICT_LINES = 51, 94, 12
END_LINE_SIZE = 48


def swizzle(data, stride):
    """Reorders rows into 16-byte by 8-row blocks, the PSP's fast texture order."""
    if stride % 16 or len(data) % (stride * 8):
        raise ConvertError("Texture size does not fit the PSP's block layout.")
    out = bytearray()
    for block_top in range(0, len(data), stride * 8):
        for left in range(0, stride, 16):
            for row in range(8):
                start = block_top + row * stride + left
                out += data[start:start + 16]
    return bytes(out)


def texture_4bit(picture, left, width):
    out = bytearray()
    for y in range(picture.height):
        row = picture.pixels[y * picture.width + left:][:width]
        # The left pixel of each pair is the low half of the byte.
        out += bytes(row[x] | (row[x + 1] << 4) for x in range(0, width, 2))
    return swizzle(bytes(out), width // 2)


def palette_words(palette):
    return struct.pack(
        "<16I", *(0xFF000000 | b << 16 | g << 8 | r for r, g, b in palette)
    )


def picture_entry(picture, palette):
    if (picture.width, picture.height) != (SCREEN_W, SCREEN_H):
        raise ConvertError("Expected a full-screen 640x400 picture.")
    return (
        struct.pack("<HH60x", picture.width, picture.height)
        + palette_words(palette)
        + texture_4bit(picture, 0, PIECE_W)
        + texture_4bit(picture, SCREEN_W - PIECE_W, PIECE_W)
    )


def sheet_entry(cells):
    width, height = cells[0].width, cells[0].height
    if width > SHEET_W or height % 8:
        raise ConvertError("These sprites do not fit a PSP texture sheet.")
    columns = SHEET_W // width
    grid = sheet(cells, columns)
    if grid.width < SHEET_W:
        padded = bytearray()
        for y in range(grid.height):
            row = grid.pixels[y * grid.width:(y + 1) * grid.width]
            padded += row.ljust(SHEET_W, b"\0")
        grid = Picture(SHEET_W, grid.height, padded, grid.palette)
    return (
        struct.pack("<4H56x", width, height, len(cells), columns)
        + texture_4bit(grid, 0, SHEET_W)
    )


def map_entry(palette, sections, order):
    if len(sections) != MAP_SECTIONS or len(order) > STAGE_LENGTH_MAX:
        raise ConvertError("A stage has an unexpected size.")
    return (
        palette_words(palette)
        + b"".join(sections)
        + struct.pack("<I", len(order))
        + bytes(order).ljust(STAGE_LENGTH_MAX, b"\0")
    )


def wide_picture_entry(picture):
    """A single picture, padded to the width of a sheet."""
    height = -(-picture.height // 8) * 8
    pixels = bytearray()
    for y in range(picture.height):
        row = picture.pixels[y * picture.width:(y + 1) * picture.width]
        pixels += row.ljust(SHEET_W, b"\0")
    pixels = pixels.ljust(SHEET_W * height, b"\0")
    return sheet_entry([Picture(SHEET_W, height, pixels)])


def bomb_picture_entry(picture):
    """A single bomb picture, padded to a 256- or 512-pixel wide texture."""
    if picture.width > 512:
        raise ConvertError("A bomb picture is too wide for a PSP texture.")
    tex_w = 256 if picture.width <= 256 else 512
    tex_h = -(-picture.height // 8) * 8
    pixels = bytearray()
    for y in range(picture.height):
        row = picture.pixels[y * picture.width:(y + 1) * picture.width]
        pixels += row.ljust(tex_w, b"\0")
    pixels = pixels.ljust(tex_w * tex_h, b"\0")
    return (
        struct.pack("<4H56x", picture.width, picture.height, tex_w, tex_h)
        + texture_4bit(Picture(tex_w, tex_h, pixels), 0, tex_w)
    )


def enemies_entry(layout):
    if len(layout.templates) > TEMPLATES_MAX or len(layout.waves) > WAVES_MAX:
        raise ConvertError("A stage has too many enemies.")
    templates = bytearray()
    for fields, script in layout.templates:
        if len(script) > SCRIPT_MAX:
            raise ConvertError("An enemy's script is too long.")
        templates += fields + script.ljust(SCRIPT_MAX, b"\0")
    waves = b"".join(
        struct.pack("<H48sH", progress, columns, 0)
        for progress, columns in layout.waves
    )
    return (
        struct.pack("<II", len(layout.templates), len(layout.waves))
        + bytes(templates).ljust(TEMPLATES_MAX * (28 + SCRIPT_MAX), b"\0")
        + waves.ljust(WAVES_MAX * 52, b"\0")
    )


def plain_text(data):
    """The PSP program only has a plain ASCII font."""
    text = unicodedata.normalize("NFKC", data.decode("cp932", "replace"))
    text = text.replace("~", "-").replace("\u301c", "-").replace("\u30fb", ".")
    text = text.replace("\uff65", ".")
    text = text.translate({0x2018: "'", 0x2019: "'", 0x201C: '"', 0x201D: '"'})
    return "".join(c if " " <= c <= "~" else "?" for c in text).rstrip()


def palette_entry(palette):
    return palette_words(palette)


def end_text_entry(bad, good, verdict):
    if (
        len(bad) != END_BAD_LINES
        or len(good) != END_GOOD_LINES
        or len(verdict) != END_VERDICT_LINES
    ):
        raise ConvertError("An ending text file has an unexpected line count.")
    return b"".join(
        line.encode("ascii")[:END_LINE_SIZE - 1].ljust(END_LINE_SIZE, b"\0")
        for line in (*bad, *good, *verdict)
    )


def text_entry(title, music_titles, dialogue):
    if len(dialogue) > DIALOGUE_BOXES * 2:
        raise ConvertError("A stage has too much dialogue.")
    lines = [title, *music_titles] + dialogue
    lines += [""] * (3 + DIALOGUE_BOXES * 2 - len(lines))
    return b"".join(
        line.encode("ascii")[:LINE_SIZE - 1].ljust(LINE_SIZE, b"\0") for line in lines
    )


def build(entries):
    def aligned(size):
        return -(-size // ALIGNMENT) * ALIGNMENT

    offset = aligned(16 + 24 * len(entries))
    table = bytearray(struct.pack("<8sII", MAGIC, VERSION, len(entries)))
    body = bytearray()
    for name, data in entries.items():
        encoded = name.encode("ascii")
        if len(encoded) > 15:
            raise ConvertError(f"Entry name too long: {name}")
        table += struct.pack("<16sII", encoded, offset + len(body), len(data))
        body += data.ljust(aligned(len(data)), b"\0")
    return bytes(table).ljust(offset, b"\0") + bytes(body)
