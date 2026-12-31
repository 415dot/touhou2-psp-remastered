"""Turns register writes for the YM2608 sound chip into samples.

The chip has six FM channels of four sine waves each, three square wave channels
and a drum kit. Its drum recordings belong to Yamaha, so the drums here are made
from sine waves and noise instead. Features that the game's music does not use
(LFO, SSG-EG, ADPCM, stereo) are left out. sound.py adds stereo of its own.
"""

import math
import random
from array import array

RATE = 44100
CLOCK = 7_987_200
FM_RATE = CLOCK / 144
BLOCK = 16  # samples between two updates of the FM envelopes
FM_CHANNELS = 6
SQUARE_CHANNELS = 3

# How loud a square wave and a drum get at most, in units of a 16-bit sample.
# One sine wave of an FM channel reaches 4095.
SQUARE_PEAK = 2700
DRUM_PEAK = 6000

_SILENT = 1023  # attenuation in steps of 6/64 dB
_SINE = [round(8191 * math.sin((i + 0.5) * math.tau / 1024)) for i in range(1024)]
_GAIN = [round(65536 * 2 ** (-i / 64)) if i < 832 else 0 for i in range(2048)]
_DETUNE = [
    (0, 0, 1, 2)] * 4 + [
    (0, 1, 2, 2), (0, 1, 2, 3), (0, 1, 2, 3), (0, 1, 2, 3), (0, 1, 2, 4),
    (0, 1, 3, 4), (0, 1, 3, 4), (0, 1, 3, 5), (0, 2, 4, 5), (0, 2, 4, 6),
    (0, 2, 4, 6), (0, 2, 5, 7), (0, 2, 5, 8), (0, 3, 6, 8), (0, 3, 6, 9),
    (0, 3, 7, 10), (0, 4, 8, 11), (0, 4, 8, 12), (0, 4, 9, 13), (0, 5, 10, 14),
    (0, 5, 11, 16), (0, 6, 12, 17), (0, 6, 13, 19), (0, 7, 14, 20),
] + [(0, 8, 16, 22)] * 4

# For every algorithm: what goes into waves 2, 3 and 4, and what is heard.
_ALGORITHMS = [
    ("a", "b", "c", "d"),
    ("", "a+b", "c", "d"),
    ("", "b", "a+c", "d"),
    ("a", "", "b+c", "d"),
    ("a", "", "c", "b+d"),
    ("a", "a", "a", "b+c+d"),
    ("a", "", "", "b+c+d"),
    ("", "", "", "a+b+c+d"),
]


def _make_loop(algorithm):
    """The samples of one block. Written out for each algorithm, for speed."""
    into2, into3, into4, heard = _ALGORITHMS[algorithm]
    lines = [
        "def loop(out, S, p1, p2, p3, p4, i1, i2, i3, i4, g1, g2, g3, g4, a, e, fb):",
        " for _ in range(BLOCK):",
        "  p1 += i1; p2 += i2; p3 += i3; p4 += i4",
        "  f = (a + e >> fb) if fb else 0",
        "  e = a",
        "  a = S[(p1 >> 10) + f & 1023] * g1 >> 16",
    ]
    for wave, number, source in (("b", 2, into2), ("c", 3, into3), ("d", 4, into4)):
        extra = f" + ({source} >> 1)" if source else ""
        lines.append(
            f"  {wave} = S[(p{number} >> 10){extra} & 1023] * g{number} >> 16"
        )
    lines.append(f"  out(({heard}) >> 1)")
    lines.append(
        " return p1 & 1048575, p2 & 1048575, p3 & 1048575, p4 & 1048575, a, e"
    )
    names = {"BLOCK": BLOCK}
    exec("\n".join(lines), names)
    return names["loop"]


_LOOPS = [_make_loop(algorithm) for algorithm in range(8)]


class _Wave:
    ATTACK, DECAY, SUSTAIN, RELEASE = range(4)

    def __init__(self):
        self.detune = self.multiple = self.level = self.scaling = 0
        self.rates = [0, 0, 0, 1]
        self.sustain = 0
        self.stage = self.RELEASE
        self.attenuation = float(_SILENT)
        self.on = False
        self.steps = [0.0] * 4

    def update(self, keycode):
        """[steps] is how far each stage of the envelope goes in one block."""
        ticks = BLOCK * FM_RATE / 3 / RATE
        for stage, rate in enumerate(self.rates):
            total = min(63, rate * 2 + (keycode >> 3 - self.scaling)) if rate else 0
            step = (4 + total % 4) / 8 * 2.0 ** (total // 4 - 11) if rate else 0.0
            if stage == self.ATTACK:
                instant = total >= 62
                step = 0.0 if instant else (1 - min(step, 8) / 16) ** ticks
            else:
                step = min(step, 8) * ticks
            self.steps[stage] = step

    def advance(self):
        stage = self.stage
        if stage == self.ATTACK:
            self.attenuation = (self.attenuation + 1) * self.steps[0] - 1
            if self.attenuation <= 0.5:
                self.attenuation = 0.0
                self.stage = self.DECAY
        elif self.attenuation < _SILENT:
            self.attenuation = min(_SILENT, self.attenuation + self.steps[stage])
            if stage == self.DECAY and self.attenuation >= self.sustain:
                self.stage = self.SUSTAIN
        return _GAIN[int(self.attenuation) + self.level]


def render_fm(writes, channel, samples):
    """Samples of one FM channel, or None if it stays silent."""
    half, number = divmod(channel, 3)
    base = half * 0x100
    key = half * 4 + number
    if not any(r == 0x28 and v & 7 == key and v >> 4 for _, r, v in writes):
        return None

    waves = [_Wave() for _ in range(4)]
    order = (waves[0], waves[2], waves[1], waves[3])  # of the registers
    phases = [0] * 4
    increments = [0] * 4
    latch = high = low = algorithm = feedback = 0
    a = e = 0
    result = array("h")
    out = result.append
    changed = True
    index, count = 0, len(writes)
    seconds = BLOCK / RATE
    quiet = [0] * BLOCK

    for block in range(-(-samples // BLOCK)):
        now = block * seconds
        while index < count and writes[index][0] <= now:
            _, register, value = writes[index]
            index += 1
            if register == 0x28:
                if value & 7 != key:
                    continue
                for i, wave in enumerate(waves):
                    on = bool(value >> 4 + i & 1)
                    if on and not wave.on:
                        phases[i] = 0
                        wave.stage = wave.ATTACK
                    elif wave.on and not on:
                        wave.stage = wave.RELEASE
                    wave.on = on
                continue
            register -= base
            if not 0x30 <= register < 0xB4 or register & 3 != number:
                continue
            changed = True
            group = register & 0xF0
            wave = order[register >> 2 & 3]
            if group == 0x30:
                wave.detune, wave.multiple = value >> 4 & 7, value & 15
            elif group == 0x40:
                wave.level = (value & 127) * 8
            elif group == 0x50:
                wave.scaling, wave.rates[0] = value >> 6, value & 31
            elif group == 0x60:
                wave.rates[1] = value & 31
            elif group == 0x70:
                wave.rates[2] = value & 31
            elif group == 0x80:
                sustain = value >> 4
                wave.sustain = (31 if sustain == 15 else sustain) * 32
                wave.rates[3] = (value & 15) * 2 + 1
            elif register == 0xA4 + number:
                latch = value & 63
            elif register == 0xA0 + number:
                high, low = latch, value
            elif register == 0xB0 + number:
                algorithm, feedback = value & 7, value >> 3 & 7

        if changed:
            changed = False
            octave, frequency = high >> 3, (high & 7) << 8 | low
            top, rest = frequency >> 10, frequency >> 7 & 7
            keycode = (
                octave << 2 | top << 1 | (int(rest > 0) if top else int(rest == 7))
            )
            for i, wave in enumerate(waves):
                detune = _DETUNE[keycode][wave.detune & 3]
                step = (frequency << octave >> 1) + (
                    -detune if wave.detune & 4 else detune
                )
                multiple = wave.multiple or 0.5
                increments[i] = round(
                    (step & 0x1FFFF) * multiple * FM_RATE / RATE
                )
                wave.update(keycode)

        gains = [wave.advance() for wave in waves]
        if any(gains):
            *phases, a, e = _LOOPS[algorithm](
                out, _SINE, *phases, *increments, *gains, a, e,
                10 - feedback if feedback else 0,
            )
        else:
            a = e = 0
            result.extend(quiet)
    del result[samples:]
    return result


def render_square(writes, channel, samples):
    """Samples of one square wave channel, which can also play noise."""
    writes = [w for w in writes if w[1] < 0x10]
    if not any(r == 8 + channel and v & 31 for _, r, v in writes):
        return None
    steps = [0.0] * (samples + 2)  # by how much the signal changes at each sample
    registers = [0] * 16
    registers[7] = 0x3F
    per_sample = CLOCK / 4 / RATE
    end = samples * per_sample
    writes = [(t * CLOCK / 4, r, v) for t, r, v in writes] + [(end, 14, 0)]

    now = 0.0
    tone_at = noise_at = envelope_at = 0.0
    tone = noise = 1
    shift = 1
    envelope_step = 32
    volume = 0
    current = 0.0
    levels = [0.0] + [SQUARE_PEAK * 2 * 2 ** (-(31 - i) / 4) for i in range(1, 32)]
    for at, register, value in writes:
        at = min(at, end)
        while True:
            period = max(1, registers[channel * 2] | (registers[channel * 2 + 1] & 15) << 8)
            use_tone = not registers[7] >> channel & 1
            use_noise = not registers[7] >> channel + 3 & 1
            volume = registers[8 + channel]
            if volume & 16:
                shape = registers[13]
                position = envelope_step
                if position >= 32:
                    if shape < 8 or shape & 1:
                        rises = shape & 4
                        hold = shape >= 8 and bool(shape & 2) != bool(rises)
                        level = 31 if hold else 0
                    else:
                        turn = position // 32 & 1 if shape & 2 else 0
                        level = position % 32
                        if bool(shape & 4) == bool(turn):
                            level = 31 - level
                else:
                    level = position if shape & 4 else 31 - position
            else:
                level = (volume & 15) * 2 + 1 if volume & 15 else 0
            on = (tone or not use_tone) and (noise or not use_noise)
            target = levels[level] if on else 0.0
            # A tone above 20 kHz only gives its average.
            if use_tone and period < 7:
                target = levels[level] / 2 if noise or not use_noise else 0.0
            if target != current:
                place, part = divmod(now / per_sample, 1)
                place = int(place)
                change = target - current
                steps[place] += change * (1 - part)
                steps[place + 1] += change * part
                current = target

            # Go on to whatever happens next.
            following = at
            if use_tone and volume & 31 and period >= 7:
                following = min(following, tone_at)
            if use_noise and volume & 31:
                following = min(following, noise_at)
            if volume & 16:
                following = min(following, envelope_at)
            if following >= at:
                now = at
                break
            now = max(now, following)
            if tone_at <= now:
                tone ^= 1
                tone_at = max(tone_at + period * 8, now)
            if noise_at <= now:
                shift = shift >> 1 | ((shift ^ shift >> 3) & 1) << 16
                noise = shift & 1
                noise_at = max(noise_at + 16 * max(1, registers[6] & 31), now)
            if envelope_at <= now:
                envelope_step += 1
                period = max(1, registers[11] | registers[12] << 8)
                envelope_at = max(envelope_at + period * 8, now)
        if at >= end:
            break
        registers[register] = value
        if register == 13:
            envelope_step = 0
            envelope_at = now + max(1, registers[11] | registers[12] << 8) * 8

    result = array("h")
    level = 0.0
    for change in steps[:samples]:
        level += change
        result.append(int(level))
    return result


def _drum_sounds():
    """Bass drum, snare drum, cymbal, hi-hat, tom and rim shot."""
    noise = random.Random(2)

    def sound(seconds, tone=0.0, start=0.0, end=0.0, slide=1.0, fall=1.0,
              hiss=0.0, hiss_fall=1.0, bright=0):
        samples = []
        phase = 0.0
        history = [0.0] * 3
        for n in range(int(seconds * RATE)):
            t = n / RATE
            phase += (end + (start - end) * math.exp(-t / slide)) / RATE
            value = noise.uniform(-1, 1)
            for i in range(bright):  # each pass takes away more of the low end
                value, history[i] = value - history[i], value
            samples.append(
                tone * math.sin(math.tau * phase) * math.exp(-t / fall)
                + hiss * value * math.exp(-t / hiss_fall)
            )
        fade = min(200, len(samples))
        for i in range(fade):
            samples[-1 - i] *= i / fade
        peak = max(map(abs, samples))
        return [s / peak for s in samples]

    return [
        (1.0, sound(0.25, 1, 170, 52, 0.022, 0.075, 0.12, 0.004)),
        (0.8, sound(0.25, 0.7, 260, 175, 0.02, 0.045, 0.6, 0.06)),
        (0.5, sound(1.0, hiss=1, hiss_fall=0.28, bright=2)),
        (0.35, sound(0.12, hiss=1, hiss_fall=0.022, bright=3)),
        (0.9, sound(0.4, 1, 190, 105, 0.05, 0.12, 0.05, 0.01)),
        (0.6, sound(0.06, 1, 1100, 900, 0.01, 0.012, 0.4, 0.008, 1)),
    ]


def render_drums(writes, samples):
    if not any(r == 0x10 and not v & 0x80 and v & 63 for _, r, v in writes):
        return None
    sounds = _drum_sounds()
    output = [0.0] * samples
    total = 0
    levels = [0] * 6
    playing = [None] * 6  # (start, volume)

    def finish(drum, end):
        if playing[drum] is None:
            return
        start, volume = playing[drum]
        playing[drum] = None
        sound = sounds[drum][1]
        end = min(end, samples, start + len(sound))
        for n in range(start, end):
            output[n] += sound[n - start] * volume

    for time, register, value in writes:
        at = int(time * RATE)
        if at >= samples:
            break
        if register == 0x11:
            total = value & 63
        elif 0x18 <= register < 0x1E:
            levels[register - 0x18] = value & 31
        elif register == 0x10:
            for drum in range(6):
                if value >> drum & 1:
                    finish(drum, at)
                    if not value & 0x80:
                        quieter = (63 - total) + (31 - levels[drum])
                        volume = DRUM_PEAK * sounds[drum][0] * 2 ** (-quieter / 8)
                        playing[drum] = at, volume
    for drum in range(6):
        finish(drum, samples)
    return array("h", map(int, output))
