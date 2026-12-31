"""IMA ADPCM: 16-bit samples in 4 bits each.

Every block can be decoded alone. It starts with the last value and the step
index, followed by two samples in each byte, the low half first.
"""

import struct

BLOCK_SAMPLES = 1024
BLOCK_BYTES = 4 + BLOCK_SAMPLES // 2

STEPS = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50,
    55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253,
    279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
    1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
    4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635,
    13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
]
_INDEX_CHANGES = [-1, -1, -1, -1, 2, 4, 6, 8]


def _table():
    """For each step index and code: the change in value and the next index."""
    table = []
    for index, step in enumerate(STEPS):
        for code in range(16):
            change = step >> 3
            if code & 1:
                change += step >> 2
            if code & 2:
                change += step >> 1
            if code & 4:
                change += step
            following = min(88, max(0, index + _INDEX_CHANGES[code & 7]))
            table.append((-change if code & 8 else change, following * 16))
    return table


_TABLE = _table()


def encode(samples):
    output = bytearray()
    row = 0
    samples = list(samples)
    samples += [0] * (-len(samples) % BLOCK_SAMPLES)
    for start in range(0, len(samples), BLOCK_SAMPLES):
        value = samples[start]
        output += struct.pack("<hBx", value, row // 16)
        codes = []
        for sample in samples[start:start + BLOCK_SAMPLES]:
            difference = sample - value
            step = STEPS[row >> 4]
            if difference < 0:
                code = 8 | min(7, -difference * 4 // step)
            else:
                code = min(7, difference * 4 // step)
            change, row = _TABLE[row + code]
            value += change
            if value > 32767:
                value = 32767
            elif value < -32768:
                value = -32768
            codes.append(code)
        output += bytes(
            low | high << 4 for low, high in zip(codes[::2], codes[1::2])
        )
    return bytes(output)


def decode(data):
    samples = []
    for start in range(0, len(data), BLOCK_BYTES):
        value, index = struct.unpack_from("<hB", data, start)
        row = index * 16
        for byte in data[start + 4:start + BLOCK_BYTES]:
            for code in (byte & 15, byte >> 4):
                change, row = _TABLE[row + code]
                value = max(-32768, min(32767, value + change))
                samples.append(value)
    return samples
