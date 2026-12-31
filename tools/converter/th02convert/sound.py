"""Converts the game's songs and sound effects to audio."""

import os
import struct
from array import array
from concurrent.futures import ProcessPoolExecutor

from . import ConvertError, adpcm, chip
from .chip import RATE
from .driver import Driver

SONGS = {"title": "op.m", "stage0": "stage0.m", "boss1": "boss1.m"}
EFFECTS = "huuma.efc"
EFFECT_COUNT = 19
EFFECT_SECONDS_MAX = 3
SONG_SECONDS_MAX = 400
# The end of a song leads back to here, when all notes from before it have ended.
LOOP_AFTER = 3.0
SEGMENT = 128 * adpcm.BLOCK_SAMPLES  # samples that one process mixes at a time
WARM_UP = 8192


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


def _mix_and_encode(parts, skip):
    mixed = mix(parts, skip)
    return adpcm.encode(mixed), max(map(abs, mixed), default=0)


def _render_effect(program, data, number):
    writes = record_effect(program, data, number)
    samples = EFFECT_SECONDS_MAX * RATE
    parts = [render_part(writes, part, samples) for part in range(PARTS)]
    mixed = mix([p for p in parts if p is not None], 0)
    end = len(mixed)
    while end and abs(mixed[end - 1]) < 24:
        end -= 1
    return adpcm.encode(mixed[:end]), end


def clip_entry(data, samples, loop_start):
    """[loop_start] is the sample to go on with after the last, or -1 to stop."""
    return struct.pack("<2Ii", RATE, samples, loop_start) + data


def convert(program, files):
    """Returns the clip of every song, by name, and those of the effects."""
    for name in [*SONGS.values(), EFFECTS]:
        if name not in files:
            raise ConvertError(f"The game's file {name} is missing.")
    with ProcessPoolExecutor(os.cpu_count()) as pool:
        effects = [
            pool.submit(_render_effect, program, files[EFFECTS], number)
            for number in range(EFFECT_COUNT)
        ]
        records = {
            name: pool.submit(record_song, program, files[file])
            for name, file in SONGS.items()
        }
        rendering = {}
        for name, record in records.items():
            writes, start, end = record.result()
            samples = round(end * RATE)
            writes = [w for w in writes if w[0] <= end]
            rendering[name] = round(start * RATE), samples, [
                pool.submit(render_part, writes, part, samples)
                for part in range(PARTS)
            ]
        mixing = {}
        for name, (start, samples, parts) in rendering.items():
            parts = [p for p in (part.result() for part in parts) if p is not None]
            mixing[name] = start, samples, [
                pool.submit(
                    _mix_and_encode,
                    [p[max(0, at - WARM_UP):at + SEGMENT] for p in parts],
                    min(at, WARM_UP),
                )
                for at in range(0, samples, SEGMENT)
            ]
        songs = {}
        for name, (start, samples, pieces) in mixing.items():
            pieces = [piece.result() for piece in pieces]
            songs[name] = clip_entry(b"".join(p[0] for p in pieces), samples, start)
        clips = []
        for effect in effects:
            data, samples = effect.result()
            clips.append(clip_entry(data, samples, -1))
    return songs, clips
