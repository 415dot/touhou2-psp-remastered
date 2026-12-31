"""Makes the music for the console's own menu from the converted title song.

  python make_music.py <TH02.DAT> <atracdenc.exe>

The result is port/art/SND0.AT3, which is not part of the repository: the song
belongs to Team Shanghai Alice. The encoder is atracdenc 0.2.3, from
https://github.com/dcherednik/atracdenc. The console ignores music that announces
more samples than it holds, or that is larger than about 500 KB together with the
moving icon. Run make_icon_video.py afterwards: it uses the room that is left.
"""

import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "converter"))
from th02convert import adpcm

SECONDS = 46
FADE_SECONDS = 4
FRAME_SAMPLES = 1024
DECODER_DELAY = 1024 + 368
SIZE_MAX = 385_000


def entry(archive, wanted):
    count, = struct.unpack_from("<I", archive, 12)
    for i in range(count):
        name, offset, size = struct.unpack_from("<16s2I", archive, 16 + i * 24)
        if name.rstrip(b"\0").decode() == wanted:
            return archive[offset:offset + size]
    raise SystemExit(f"{wanted} is missing.")


def excerpt(clip):
    """The start of a stereo song, fading out at the end."""
    rate, _, _, channels = struct.unpack_from("<2IiI", clip)
    assert channels == 2
    samples = SECONDS * rate
    blocks = -(-samples // adpcm.BLOCK_SAMPLES) * 2
    size = adpcm.BLOCK_BYTES
    data = clip[16:16 + blocks * size]
    left, right = (
        adpcm.decode(b"".join(data[at:at + size] for at in range(side * size, len(data), 2 * size)))
        for side in (0, 1)
    )
    fade = FADE_SECONDS * rate
    result = bytearray()
    for i in range(samples):
        level = min(1, (samples - i) / fade)
        result += struct.pack("<2h", round(left[i] * level), round(right[i] * level))
    return rate, bytes(result)


def with_loop(encoded, rate):
    """Adds the length and a loop over everything to the encoder's file."""
    assert encoded[:4] == b"RIFF" and encoded[8:16] == b"WAVEfmt "
    format_size, = struct.unpack_from("<I", encoded, 16)
    at = 20 + format_size
    assert encoded[at:at + 4] == b"data"
    size, = struct.unpack_from("<I", encoded, at + 4)
    data = encoded[at + 8:at + 8 + size]
    frame_bytes, = struct.unpack_from("<H", encoded, 32)
    samples = min(SECONDS * rate, len(data) // frame_bytes * FRAME_SAMPLES - DECODER_DELAY)
    fact = struct.pack("<4s3I", b"fact", 8, samples, 1024)
    loop = struct.pack(
        "<4s16I", b"smpl", 60, 0, 0, round(1e9 / rate), 60, 0, 0, 0, 1, 0,
        0, 0, 1024, 1024 + samples - 1, 0, 0,
    )
    body = encoded[8:at] + fact + loop + struct.pack("<4sI", b"data", len(data)) + data
    return struct.pack("<4sI", b"RIFF", len(body)) + body


def main():
    archive, encoder = Path(sys.argv[1]).read_bytes(), Path(sys.argv[2]).resolve()
    rate, samples = excerpt(entry(archive, "song.title"))
    with tempfile.TemporaryDirectory() as folder:
        source, target = Path(folder) / "in.wav", Path(folder) / "out.at3"
        with wave.open(str(source), "wb") as file:
            file.setparams((2, 2, rate, 0, "NONE", ""))
            file.writeframes(samples)
        subprocess.run(
            [encoder, "-e", "atrac3_lp4", "-i", source, "-o", target], check=True,
            stdout=subprocess.DEVNULL,
        )
        music = with_loop(target.read_bytes(), rate)
    assert len(music) <= SIZE_MAX
    (ROOT / "port" / "art" / "SND0.AT3").write_bytes(music)
    print(f"SND0.AT3: {len(music)} bytes, {SECONDS} seconds")


if __name__ == "__main__":
    main()
