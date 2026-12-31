"""Converts the game's songs and sound effects to audio."""

import os
import struct
from array import array
from concurrent.futures import ProcessPoolExecutor

from . import ConvertError, adpcm, chip
from .chip import RATE
from .driver import Driver

# Names of the entries in TH02.DAT. Those of a stage must be neighbours.
SONGS = {
    "title": "op.m",
    "song0.stage": "stage0.m", "song0.boss": "boss1.m",
    "song1.stage": "stage1.m", "song1.boss": "boss4.m",
    "song2.stage": "stage2.m", "song2.boss": "boss2.m",
    "song3.stage": "stage3.m", "song3.boss": "boss3.m",
    "song4.stage": "stage4.m", "song4.boss": "mima.m",
    "song5.stage": "stage5.m", "song5.boss": "boss5.m",
    "song8.end1": "end1.m",
    "song9.staff": "ending.m",
}
STAGES = 6
EFFECTS = "huuma.efc"
EFFECT_COUNT = 19
EFFECT_SECONDS_MAX = 3
SONG_SECONDS_MAX = 400
# The end of a song leads back to here, when all notes from before it have ended.
LOOP_AFTER = 3.0
SEGMENT = 128 * adpcm.BLOCK_SAMPLES  # samples that one process mixes at a time
# How much of what came before a segment still sounds in it, because of the echo.
WARM_UP = 56 * 1024

# Stereo and echo are the port's own, the original is mono. Six FM parts, then
# three square waves.
PLACES = (-0.05, -0.3, 0.3, -0.18, 0.18, 0.0, -0.35, 0.35, 0.05)
ECHO_LEFT = round(0.19 * RATE)
ECHO_RIGHT = round(0.27 * RATE)
ECHO_AGAIN = 0.25
ECHO_LEVEL = 0.2
ECHO_TONE = 0.3


def record_song(program, data):
    """Returns what the driver writes and the loop's start and end in seconds."""
    driver = Driver(program)
    driver.play_song(data)
    times = []
    while len(times) < 2:
        if driver.time > SONG_SECONDS_MAX or not driver.run_to_next_timer():
            raise ConvertError("A song does not repeat.")
        if driver.loops() > len(times):
            times.append(driver.time)
    length = times[1] - times[0]
    start = times[0] - length + LOOP_AFTER
    return driver.writes, start, start + length


def record_effect(program, data, number):
    driver = Driver(program)
    driver.load_effects(data)
    driver.writes.clear()
    driver.play_effect(number)
    driver.run_until(EFFECT_SECONDS_MAX)
    return driver.writes


def render_part(writes, part, samples):
    if part < chip.FM_CHANNELS:
        return chip.render_fm(writes, part, samples)
    part -= chip.FM_CHANNELS
    if part < chip.SQUARE_CHANNELS:
        return chip.render_square(writes, part, samples)
    return chip.render_drums(writes, samples)


PARTS = chip.FM_CHANNELS + chip.SQUARE_CHANNELS + 1


def pitch(part):
    """A rough measure of how high a part plays, for finding the bass."""
    crossings = sum(a < 0 <= b for a, b in zip(part, part[1:]))
    return crossings / (sum(map(bool, part)) or 1)


def places(parts):
    """Where each part of a song stands, from -1 (left) to 1 (right)."""
    result = list(PLACES)
    fm = [i for i in range(chip.FM_CHANNELS) if parts[i] is not None]
    if fm:
        # Low notes belong in the middle.
        bass = min(fm, key=lambda i: pitch(parts[i]))
        center = min(fm, key=lambda i: abs(result[i]))
        result[bass], result[center] = result[center], result[bass]
    return result


def mix(parts, skip):
    """Adds the parts up and removes any constant offset, like the real output."""
    output = array("h")
    before = value = 0.0
    if not parts:
        return output
    for total in map(sum, zip(*parts)):
        value = value * 0.9985 + total - before
        before = total
        output.append(
            32767 if value > 32767 else -32768 if value < -32768 else int(value)
        )
    return output[skip:]


def mix_stereo(parts, skip):
    """[parts] are pairs of a place and samples, or None for the drums, which
    stand in the middle and get no echo. Left and right add up to the same sound
    that mix() gives, apart from the echo."""
    count = len(parts[0][1]) if parts else 0
    left = [0.0] * count
    right = [0.0] * count
    dry = [0] * count
    for place, samples in parts:
        if place is None:
            dry = samples
            continue
        to_left, to_right = 1 - place, 1 + place
        left = [a + b * to_left for a, b in zip(left, samples)]
        right = [a + b * to_right for a, b in zip(right, samples)]

    # Every echo comes back from the other side, softer and darker.
    line_left = [0.0] * ECHO_LEFT
    line_right = [0.0] * ECHO_RIGHT
    at_left = at_right = 0
    dark_left = dark_right = 0.0
    before_left = before_right = value_left = value_right = 0.0
    out_left, out_right = array("h"), array("h")
    for a, b, drums in zip(left, right, dry):
        # Like in mix(): no constant offset.
        total = a + drums
        value_left = value_left * 0.9985 + total - before_left
        before_left = total
        total = b + drums
        value_right = value_right * 0.9985 + total - before_right
        before_right = total

        echo_left, echo_right = line_left[at_left], line_right[at_right]
        dark_left += (value_right - drums + echo_right * ECHO_AGAIN - dark_left) * ECHO_TONE
        dark_right += (value_left - drums + echo_left * ECHO_AGAIN - dark_right) * ECHO_TONE
        line_left[at_left], line_right[at_right] = dark_left, dark_right
        at_left = at_left + 1 if at_left + 1 < ECHO_LEFT else 0
        at_right = at_right + 1 if at_right + 1 < ECHO_RIGHT else 0

        a = value_left + echo_left * ECHO_LEVEL
        b = value_right + echo_right * ECHO_LEVEL
        out_left.append(32767 if a > 32767 else -32768 if a < -32768 else int(a))
        out_right.append(32767 if b > 32767 else -32768 if b < -32768 else int(b))
    return out_left[skip:], out_right[skip:]


def _mix_and_encode(parts, skip):
    """Left and right blocks alternate."""
    left, right = map(adpcm.encode, mix_stereo(parts, skip))
    size = adpcm.BLOCK_BYTES
    return b"".join(
        left[at:at + size] + right[at:at + size] for at in range(0, len(left), size)
    )


def _render_effect(program, data, number):
    writes = record_effect(program, data, number)
    samples = EFFECT_SECONDS_MAX * RATE
    parts = [render_part(writes, part, samples) for part in range(PARTS)]
    mixed = mix([p for p in parts if p is not None], 0)
    end = len(mixed)
    while end and abs(mixed[end - 1]) < 24:
        end -= 1
    return adpcm.encode(mixed[:end]), end


def clip_entry(data, samples, loop_start, channels):
    """[loop_start] is the sample to go on with after the last, or -1 to stop."""
    return struct.pack("<2IiI", RATE, samples, loop_start, channels) + data


def convert(program, files, progress=lambda done: None):
    """Returns the clip of every song, by name, and those of the effects."""
    for name in [*SONGS.values(), EFFECTS]:
        if name not in files:
            raise ConvertError(f"The game's file {name} is missing.")
    # Windows can't wait for more than 61 processes.
    pool = ProcessPoolExecutor(min(os.cpu_count() or 1, 61))
    try:
        return _convert(pool, program, files, progress)
    finally:
        pool.shutdown(cancel_futures=True)


def _convert(pool, program, files, progress):
    effects = [
        pool.submit(_render_effect, program, files[EFFECTS], number)
        for number in range(EFFECT_COUNT)
    ]
    records = {
        name: pool.submit(record_song, program, files[file])
        for name, file in SONGS.items()
    }
    rendering = {}
    for at, (name, record) in enumerate(records.items()):
        writes, start, end = record.result()
        samples = round(end * RATE)
        writes = [w for w in writes if w[0] <= end]
        rendering[name] = round(start * RATE), samples, [
            pool.submit(render_part, writes, part, samples)
            for part in range(PARTS)
        ]
        progress(0.3 * (at + 1) / len(records))
    mixing = {}
    for done, (name, (start, samples, parts)) in enumerate(rendering.items()):
        parts = [part.result() for part in parts]
        parts = [
            (place, part)
            for place, part in zip(places(parts) + [None], parts)
            if part is not None
        ]
        mixing[name] = start, samples, [
            pool.submit(
                _mix_and_encode,
                [(place, p[max(0, at - WARM_UP):at + SEGMENT]) for place, p in parts],
                min(at, WARM_UP),
            )
            for at in range(0, samples, SEGMENT)
        ]
        progress(0.3 + 0.4 * (done + 1) / len(rendering))
    songs = {}
    for name, (start, samples, pieces) in mixing.items():
        data = b"".join(piece.result() for piece in pieces)
        songs[name] = clip_entry(data, samples, start, 2)
        progress(0.7 + 0.3 * len(songs) / len(mixing))
    clips = []
    for effect in effects:
        data, samples = effect.result()
        clips.append(clip_entry(data, samples, -1, 1))
    return songs, clips
