"""Unpacks 東方封魔.録, the archive that holds the game's pictures and music."""

import struct

from . import ConvertError

TYPE_RLE = 0x9595
TYPE_RAW = 0xF388
HEADER_SIZE = 32
KEY = 0x12


def is_archive(data):
    return (
        len(data) >= HEADER_SIZE
        and struct.unpack_from("<H", data)[0] in (TYPE_RLE, TYPE_RAW)
    )


def rle_decode(data):
    """A byte equal to the one before it is followed by a count of extra copies."""
    out = bytearray()
    previous = None
    i = 0
    while i < len(data):
        byte = data[i]
        i += 1
        out.append(byte)
        if byte == previous and i < len(data):
            out += bytes([byte]) * data[i]
            i += 1
        previous = byte
    return bytes(out)


def unpack(data):
    """Returns {LOWERCASE NAME: contents}, verified against the stored sizes."""
    files = {}
    position = 0
    while position + HEADER_SIZE <= len(data):
        kind = struct.unpack_from("<H", data, position)[0]
        if kind == 0:
            break
        if kind not in (TYPE_RLE, TYPE_RAW):
            raise ConvertError("The game archive has an unknown entry type.")
        raw_name = data[position + 3:position + 16].split(b"\0")[0]
        name = bytes(b ^ 0xFF for b in raw_name).decode("cp932").lower()
        packed, unpacked, offset = struct.unpack_from("<III", data, position + 16)
        body = data[offset:offset + packed]
        if len(body) != packed:
            raise ConvertError(f"The game archive is cut short at {name}.")
        body = bytes(b ^ KEY for b in body)
        if kind == TYPE_RLE:
            body = rle_decode(body)
        if len(body) != unpacked:
            raise ConvertError(
                f"{name} unpacked to {len(body)} bytes instead of {unpacked}."
            )
        files[name] = body
        position += HEADER_SIZE
    return files


def find_and_unpack(disk_files):
    archives = [d for d in disk_files.values() if is_archive(d)]
    if len(archives) != 1:
        raise ConvertError("Touhou 2's data archive was not found on this disk.")
    return unpack(archives[0])
