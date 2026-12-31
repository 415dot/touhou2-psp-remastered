"""Writes PMF files, the video format of the console's own menu.

A PMF file is a 2048 byte header and an MPEG program stream with H.264 video. The
menu ignores files that differ from what Sony's tools write, so the layout follows
the findings of https://github.com/TotalKommando/psp-media-toolkit (MIT licence).
"""

import re
import struct
import subprocess

PACK = 2048
CLOCK = 90000
FIRST_TIME = 90000
FRAME_TIME = 3003
X264 = (
    "keyint=48:min-keyint=8:scenecut=40:ref=1:bframes=0:weightp=0:vbv-maxrate=600:"
    "vbv-bufsize=600:nal-hrd=vbr:aud=1:range=pc:threads=2"
)


def u16(*values):
    return struct.pack(f">{len(values)}H", *values)


def u32(value):
    return struct.pack(">I", value)


def encode(source, folder, rate):
    target = folder / "video.264"
    for part in "12":
        subprocess.run(
            ["ffmpeg", "-y", "-v", "error", "-i", source, "-an",
             "-vf", "scale=144:80:out_range=full,format=yuv420p",
             "-c:v", "libx264", "-preset", "veryslow", "-profile:v", "main",
             "-level:v", "2.1", "-b:v", f"{rate}k", "-pass", part,
             "-passlogfile", folder / "pass", "-x264-params", X264, "-f", "h264", target],
            check=True,
        )
    return target.read_bytes()


def split_pictures(stream):
    """One (bytes, is a key picture) for every picture of an H.264 stream."""
    starts = [match.start() for match in re.finditer(b"\0\0\1", stream)]
    pictures = []
    for start, end in zip(starts, starts[1:] + [len(stream)]):
        unit = stream[start + 3:end]
        if end < len(stream):
            unit = unit.rstrip(b"\0")
        kind = unit[0] & 31
        if kind == 9:
            pictures.append([b"", False])
        if kind == 12 or (kind == 6 and unit[1] == 5):
            continue  # Padding, and the encoder's own description.
        pictures[-1][0] += (b"\0\0\0\1" if kind in (7, 8, 9) else b"\0\0\1") + unit
        pictures[-1][1] |= kind == 5
    return pictures


def time_stamp(prefix, value):
    return bytes([
        prefix | (value >> 30 & 7) << 1 | 1, value >> 22 & 255, (value >> 15 & 127) << 1 | 1,
        value >> 7 & 255, (value & 127) << 1 | 1,
    ])


def pack_header(value):
    base, rest = divmod(value, 300)
    bits = (
        1 << 46 | (base >> 30 & 7) << 43 | 1 << 42 | (base >> 15 & 0x7FFF) << 27 | 1 << 26
        | (base & 0x7FFF) << 11 | 1 << 10 | rest << 1 | 1
    )
    return b"\0\0\1\xba" + bits.to_bytes(6, "big") + (25000 << 2 | 3).to_bytes(3, "big") + b"\xf8"


def group_packs(pictures, group, is_first, last):
    """The packs for one key picture and those that follow it."""
    data = b"".join(pictures[i][0] for i in group)
    offsets, at = [], 0
    for i in group:
        offsets.append(at)
        at += len(pictures[i][0])
    table = b"".join(
        u16(0 if i == group[-1] else 0x80, len(pictures[i][0])) for i in group)
    index = (
        b"\x01\xe0" + u16(*((0, 0, 1, 1, 0, 0) if is_first else (0, 1, 1, 2, 0, 0)))
        + u16(2 + 4 * len(group), len(group)) + table
    )
    packs, at = [], 0
    while at < len(data):
        leads = at == 0
        pack = b""
        if leads and is_first:
            pack += bytes.fromhex("000001BB000C80C35180F07FB9E050BDE008")
        if leads:
            pack += b"\0\0\1\xbf" + u16(len(index)) + index
        space = PACK - 14 - len(pack)

        def starting(length):
            return next((group[i] for i, o in enumerate(offsets) if at <= o < at + length), None)

        extra = 13 if leads else 0
        if not leads:
            picture = starting(space - 19)
            if picture is not None and picture >= last + 16:
                extra = 10
        size = min(len(data) - at, space - 9 - extra)
        stamps, flags = b"", 0
        if extra:
            last = starting(size)
            shown = FIRST_TIME + FRAME_TIME * last
            stamps = time_stamp(0x30, shown) + time_stamp(0x10, shown - FRAME_TIME)
            flags = 0xC0
            if leads:
                stamps += b"\x1e\x60\x50"
                flags = 0xC1
        left = space - 9 - extra - size
        stuffing = left if left < 6 else 0
        left -= stuffing
        pack += (
            b"\0\0\1\xe0" + u16(3 + extra + stuffing + size)
            + bytes([0x81, flags, extra + stuffing]) + stamps + b"\xff" * stuffing
            + data[at:at + size]
        )
        at += size
        if left:
            pack += b"\0\0\1\xbe" + u16(left - 6) + b"\xff" * (left - 6)
        assert len(pack) == PACK - 14
        packs.append(pack)
    return packs, last


def write(pictures):
    groups = []
    for i, (_, is_key) in enumerate(pictures):
        if is_key:
            groups.append([])
        groups[-1].append(i)
    packs, last = [], 0
    for i, group in enumerate(groups):
        more, last = group_packs(pictures, group, i == 0, last)
        packs += more
    length = len(pictures) * FRAME_TIME
    pace = max(44237, min(FRAME_TIME * 300, length * 300 // len(packs)))
    start = (FIRST_TIME - FRAME_TIME - 76850) * 300
    stream = b"".join(pack_header(start + i * pace) + p for i, p in enumerate(packs))
    span = FIRST_TIME.to_bytes(6, "big") + (FIRST_TIME + length).to_bytes(6, "big")
    header = bytearray(PACK)
    header[0:16] = b"PSMF0014" + u32(PACK) + u32(len(stream))
    info = (
        u32(0x3E) + span + u32(25000) + u32(CLOCK) + b"\1\1" + u32(0x24) + span + u16(1)
        + u32(0x12) + u16(1) + bytes([0xE0, 0, 0x20, 0x50] + [0] * 8 + [9, 5, 0, 0])
    )
    header[0x50:0x50 + len(info)] = info
    assert 0x50 + len(info) == 0x92
    return bytes(header) + stream


def make(source, folder, size_max):
    """The best looking file that fits, and its bit rate."""
    rate = 300
    while True:
        pictures = split_pictures(encode(source, folder, rate))
        video = write(pictures)
        if len(video) <= size_max:
            break
        rate = int(rate * size_max / len(video) * 0.98)
    # What ffmpeg reads back has to be what went in.
    stream = folder / "check.ps"
    stream.write_bytes(video[PACK:])
    back = subprocess.run(
        ["ffmpeg", "-v", "error", "-f", "mpeg", "-i", stream, "-c", "copy", "-f", "h264", "-"],
        capture_output=True, check=True,
    )
    assert back.stdout == b"".join(data for data, _ in pictures)
    return video, rate


def preview(video, folder, target):
    """Twenty of the finished pictures on one sheet, twice as large."""
    stream = folder / "check.ps"
    stream.write_bytes(video[PACK:])
    subprocess.run(
        ["ffmpeg", "-y", "-v", "error", "-f", "mpeg", "-i", stream, "-vf",
         "select='not(mod(n,12))',scale=288:160:flags=lanczos,tile=5x4", "-frames:v", "1", target],
        check=True,
    )
