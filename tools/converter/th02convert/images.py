"""Decodes the game's 16-colour pictures, sprites and stage tiles.

Every decoder returns pixels as one palette index (0-15) per byte, row by row.
"""

import struct
import zlib

from . import ConvertError

MPN_TILE = 16
MAP_SECTIONS = 16
MAP_ROWS = 8
MAP_COLUMNS = 24
MAP_MAGIC = b"MIKO_MAP  "


class Picture:
    def __init__(self, width, height, pixels, palette=None):
        if len(pixels) != width * height:
            raise ConvertError("A picture has the wrong number of pixels.")
        self.width = width
        self.height = height
        self.pixels = bytes(pixels)
        self.palette = palette


def palette_from_bytes(data, order="rgb"):
    """PC-98 colours have 4 bits per channel; the top half of each byte counts."""
    if len(data) != 48:
        raise ConvertError("A palette is cut short.")
    index = [order.index(c) for c in "rgb"]
    return [
        tuple((data[i * 3 + c] >> 4) * 17 for c in index) for i in range(16)
    ]


def read_rgb(data):
    """.rgb files store each channel as a plain 0-15 value."""
    if len(data) != 48:
        raise ConvertError("A palette file has the wrong size.")
    return [tuple((v & 15) * 17 for v in data[i:i + 3]) for i in range(0, 48, 3)]


class _Bits:
    def __init__(self, data, position):
        self.data = data
        self.position = position * 8
        self.end = len(data) * 8

    def bit(self):
        position = self.position
        if position >= self.end:
            raise ConvertError("A picture file is cut short.")
        self.position = position + 1
        return (self.data[position >> 3] >> (7 - (position & 7))) & 1

    def bits(self, count):
        value = 0
        for _ in range(count):
            value = (value << 1) | self.bit()
        return value


def read_pi(data):
    """Pi: colours come from a most-recently-used table chosen by the pixel to the
    left, and repeated areas are copied from one of five nearby positions."""
    if data[:2] != b"Pi":
        raise ConvertError("Not a Pi picture.")
    position = data.index(b"\x1a", 2) + 1
    position = data.index(b"\0", position) + 1
    mode, _aspect_x, _aspect_y, depth = data[position:position + 4]
    if depth != 4:
        raise ConvertError("Only 16-colour Pi pictures are supported.")
    position += 4 + 4  # the four letters name the program that saved the file
    position += 2 + struct.unpack_from(">H", data, position)[0]
    width, height = struct.unpack_from(">HH", data, position)
    position += 4
    palette = None
    if not mode & 0x80:
        palette = palette_from_bytes(data[position:position + 48])
        position += 48
    if not (0 < width <= 1024 and 0 < height <= 1024 and width % 2 == 0):
        raise ConvertError("A Pi picture has an unexpected size.")

    stream = _Bits(data, position)
    # Most recent colour first.
    recent = [[(left - i) & 15 for i in range(16)] for left in range(16)]

    def colour(left):
        if stream.bit():
            index = stream.bits(1)
        elif not stream.bit():
            index = 2 + stream.bits(1)
        elif not stream.bit():
            index = 4 + stream.bits(2)
        else:
            index = 8 + stream.bits(3)
        row = recent[left]
        value = row.pop(index)
        row.insert(0, value)
        return value

    first = colour(0)
    second = colour(first)
    out = bytearray(bytes((first, second)) * width)  # two imaginary rows on top
    total = width * (height + 2)
    distances = (0, width, width * 2, width - 1, width + 1)
    last = None
    while len(out) < total:
        source = stream.bits(2)
        if source == 3:
            source += stream.bit()
        if source == last:
            while True:
                left = colour(out[-1])
                out.append(left)
                out.append(colour(left))
                if not stream.bit():
                    break
            last = None
            continue
        size = 0
        while stream.bit():
            size += 1
            if size > 24:
                raise ConvertError("A Pi picture is damaged.")
        length = 2 * ((1 << size) | stream.bits(size))
        distance = distances[source]
        if source == 0:
            distance = 2 if out[-1] == out[-2] else 4
        length = min(length, total - len(out))
        while length > 0:
            start = len(out) - distance
            piece = out[start:start + min(length, distance)]
            out += piece
            length -= len(piece)
        last = source
    return Picture(width, height, out[width * 2:total], palette)


def read_bfnt(data):
    """BFNT sprite sheet. Returns a list with one Picture per sprite."""
    if data[:5] != b"BFNT\x1a":
        raise ConvertError("Not a BFNT sprite file.")
    colour_flags = data[5]
    width, height, first, final = struct.unpack_from("<4H", data, 8)
    extended = struct.unpack_from("<H", data, 28)[0]
    position = 32 + extended
    palette = None
    if colour_flags & 0x80:
        palette = palette_from_bytes(data[position:position + 48], "brg")
        position += 48
    depth = (colour_flags & 0x7F) + 1
    if depth not in (1, 4):
        raise ConvertError("A sprite file has an unexpected colour depth.")
    size = width * height * depth // 8
    sprites = []
    for _ in range(final - first + 1):
        body = data[position:position + size]
        if len(body) != size:
            raise ConvertError("A sprite file is cut short.")
        position += size
        if depth == 4:
            pixels = bytes(v for b in body for v in (b >> 4, b & 15))
        else:
            pixels = bytes((b >> s) & 1 for b in body for s in range(7, -1, -1))
        sprites.append(Picture(width, height, pixels, palette))
    return sprites


def read_mpn(data):
    """Stage tiles: 16x16, four bit planes in blue, red, green, bright order."""
    if data[:4] != b"MPTN":
        raise ConvertError("Not a stage tile file.")
    count = data[4] + 1
    palette = palette_from_bytes(data[6:54])
    if len(data) != 54 + count * 128:
        raise ConvertError("A stage tile file has the wrong size.")
    tiles = []
    for i in range(count):
        body = data[54 + i * 128:54 + (i + 1) * 128]
        pixels = bytearray()
        for offset in range(32):
            planes = [body[p * 32 + offset] for p in range(4)]
            for shift in range(7, -1, -1):
                pixels.append(
                    sum(((planes[p] >> shift) & 1) << p for p in range(4))
                )
        tiles.append(Picture(MPN_TILE, MPN_TILE, pixels, palette))
    return tiles


def read_map(data):
    """Returns 16 sections, each 8 rows of 24 tile numbers."""
    size = MAP_ROWS * MAP_COLUMNS
    if (data[:10] != MAP_MAGIC) or len(data) != 10 + MAP_SECTIONS * size:
        raise ConvertError("A stage map has the wrong format.")
    return [data[10 + i * size:10 + (i + 1) * size] for i in range(MAP_SECTIONS)]


def sheet(pictures, columns):
    """Lays equally sized pictures out in a grid."""
    width, height = pictures[0].width, pictures[0].height
    rows = -(-len(pictures) // columns)
    out = bytearray(width * columns * height * rows)
    stride = width * columns
    for i, picture in enumerate(pictures):
        left = (i % columns) * width
        top = (i // columns) * height
        for y in range(height):
            start = (top + y) * stride + left
            out[start:start + width] = picture.pixels[y * width:(y + 1) * width]
    return Picture(stride, height * rows, out, pictures[0].palette)


def to_png(picture, palette=None):
    palette = palette or picture.palette or [(i * 17,) * 3 for i in range(16)]

    def chunk(kind, body):
        return (
            struct.pack(">I", len(body)) + kind + body
            + struct.pack(">I", zlib.crc32(kind + body))
        )

    width = picture.width
    rows = b"".join(
        b"\0" + picture.pixels[y * width:(y + 1) * width]
        for y in range(picture.height)
    )
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", width, picture.height, 8, 3, 0, 0, 0))
        + chunk(b"PLTE", b"".join(bytes(c) for c in palette))
        + chunk(b"IDAT", zlib.compress(rows, 9))
        + chunk(b"IEND", b"")
    )


def stage_picture(tiles, sections, order):
    """Draws a whole stage background, with the start of the stage at the bottom."""
    row_ids = [
        sections[section][row * MAP_COLUMNS:(row + 1) * MAP_COLUMNS]
        for section in order for row in range(MAP_ROWS)
    ]
    out = bytearray()
    for ids in reversed(row_ids):
        for y in range(MPN_TILE):
            for tile in ids:
                # Some maps name tiles past the end of the tile file.
                if tile < len(tiles):
                    start = y * MPN_TILE
                    out += tiles[tile].pixels[start:start + MPN_TILE]
                else:
                    out += bytes(MPN_TILE)
    return Picture(
        MAP_COLUMNS * MPN_TILE, len(row_ids) * MPN_TILE, out, tiles[0].palette
    )
