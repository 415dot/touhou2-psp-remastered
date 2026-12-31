"""Draws the port's own textures: effects, letters and the HUD.

Needs Pillow and numpy, and the two fonts named below (both SIL OFL 1.1). Inter
is only for the names on the pictures of the console's buttons. The
results in port/assets are part of the repository, so this only has to run
again after a change.

  python make_assets.py <ShipporiMincho-Bold.ttf> <Inter variable font>
"""

import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT = Path(__file__).resolve().parents[2] / "port" / "assets"
SCALE = 4  # shapes are drawn larger and then scaled down

GOLD = (222, 178, 92)
PAPER = (246, 236, 212)
RED = (190, 32, 44)


def swizzle(rows):
    """[rows] is a 2D array of bytes, one line per texture row."""
    height, stride = rows.shape
    assert stride % 16 == 0 and height % 8 == 0
    blocks = rows.reshape(height // 8, 8, stride // 16, 16)
    return blocks.transpose(0, 2, 1, 3).tobytes()


def down(image, factor=SCALE):
    return image.resize(
        (image.width // factor, image.height // factor), Image.LANCZOS
    )


def write(name, data):
    (OUT / name).write_bytes(data)
    print(f"{name}: {len(data)} bytes")


# Effects: one 512x512 texture that only holds brightness.

def effects():
    sheet = np.zeros((512, 512))

    def grid(w, h):
        y, x = np.mgrid[0:h, 0:w]
        return (x + 0.5) * 2 / w - 1, (y + 0.5) * 2 / h - 1

    def put(x, y, picture):
        h, w = picture.shape
        sheet[y:y + h, x:x + w] = np.clip(picture, 0, 1)

    x, y = grid(64, 64)
    r = np.hypot(x, y)
    put(0, 0, np.clip(1 - r, 0, 1) ** 2.0)  # glow
    put(64, 0, np.exp(-((r - 0.82) / 0.07) ** 2) * (r < 0.99))  # ring
    x, y = grid(32, 32)
    r = np.hypot(x, y)
    put(128, 0, np.clip((0.94 - r) * 16, 0, 1))  # disc
    put(128, 32, np.clip(  # star
        np.exp(-np.abs(x) * 14 - np.abs(y) * 2.6)
        + np.exp(-np.abs(y) * 14 - np.abs(x) * 2.6), 0, 1
    ) * np.clip((1 - r) * 3, 0, 1) * 1.2)
    x, y = grid(64, 16)
    put(160, 0, np.clip(1 - np.abs(x), 0, 1) ** 1.2 * np.exp(-(y * 2.4) ** 2) * (np.abs(y) < 0.93))

    # Magic circle.
    size = 128 * SCALE
    image = Image.new("L", (size, size))
    d = ImageDraw.Draw(image)
    c = size / 2

    def ring(radius, width, value):
        r = radius * c
        d.ellipse((c - r, c - r, c + r, c + r), outline=value, width=round(width * SCALE))

    def corner(radius, turn):
        a = turn * math.tau
        return c + math.cos(a) * radius * c, c + math.sin(a) * radius * c

    ring(0.97, 1.6, 255)
    ring(0.92, 0.8, 200)
    ring(0.70, 1.2, 230)
    ring(0.34, 1.0, 220)
    for turn in (0, 1 / 8):
        points = [corner(0.70, turn + i / 4) for i in range(5)]
        d.line(points, fill=210, width=round(1.1 * SCALE))
    # The eight trigrams between the two outer rings.
    for i in range(8):
        tile = Image.new("L", (24 * SCALE, 24 * SCALE))
        t = ImageDraw.Draw(tile)
        for line in range(3):
            top = (6 + line * 4.2) * SCALE
            if i >> line & 1:
                t.rectangle((5 * SCALE, top, 19 * SCALE, top + 2 * SCALE), fill=255)
            else:
                t.rectangle((5 * SCALE, top, 11 * SCALE, top + 2 * SCALE), fill=255)
                t.rectangle((13 * SCALE, top, 19 * SCALE, top + 2 * SCALE), fill=255)
        tile = tile.rotate(-(i * 45 + 90), Image.BICUBIC)
        at = corner(0.81, i / 8)
        image.paste(255, (round(at[0]) - 12 * SCALE, round(at[1]) - 12 * SCALE), tile)
    put(0, 64, np.asarray(down(image)) / 255)

    # The light half of a yin-yang orb. A disc goes behind it.
    size = 64 * SCALE
    image = Image.new("L", (size, size))
    d = ImageDraw.Draw(image)
    m = 2 * SCALE
    d.pieslice((m, m, size - m, size - m), 90, 270, fill=255)
    half = (size - 2 * m) / 2
    d.ellipse((size / 2 - half / 2, m, size / 2 + half / 2, m + half), fill=255)
    d.ellipse((size / 2 - half / 2, m + half, size / 2 + half / 2, m + 2 * half), fill=0)
    dot = half / 7
    d.ellipse((size / 2 - dot, m + half / 2 - dot, size / 2 + dot, m + half / 2 + dot), fill=0)
    d.ellipse((size / 2 - dot, m + half * 1.5 - dot, size / 2 + dot, m + half * 1.5 + dot), fill=255)
    put(128, 64, np.asarray(down(image)) / 255)

    # The lower right quarter of the ring that shows a boss's health: the band,
    # and the thin lines on both sides of it.
    y, x = np.mgrid[0:64, 0:64]
    r = np.hypot(x, y) - 59.5
    put(192, 64, np.clip(2.1 - np.abs(r), 0, 1))
    put(128, 128, np.clip(1.15 - np.abs(np.abs(r) - 2.4), 0, 1))
    put(0, 256, emblem_rika())
    put(128, 256, emblem_meira())
    put(0, 384, emblem_stones())
    put(128, 384, emblem_marisa())
    put(256, 0, emblem_mima())
    put(384, 0, emblem_sigma())
    # A straight piece of a line, soft on its long sides only.
    x, y = grid(16, 16)
    put(0, 192, np.clip((0.9 - np.abs(y)) * 5, 0, 1))
    # More small pictures fit at (16, 192).
    write("effects.bin", swizzle((sheet * 255).round().astype(np.uint8)))
    Image.fromarray((sheet * 255).astype(np.uint8)).save(PREVIEW / "effects.png")


# What appears behind a boss when it attacks. Each boss has its own.

def emblem(draw_shapes):
    """[draw_shapes] gets a pen, and a function that turns polar positions into
    places on the paper. The radius goes from 0 to 1, one turn is 1."""
    size = 128 * SCALE
    image = Image.new("L", (size, size))
    c = size / 2

    def at(radius, turn):
        a = turn * math.tau
        return c + math.cos(a) * radius * c, c + math.sin(a) * radius * c

    def circle(d, radius, width, value):
        r = radius * c
        box = (c - r, c - r, c + r, c + r)
        if width:
            d.ellipse(box, outline=value, width=round(width * SCALE))
        else:
            d.ellipse(box, fill=value)

    draw_shapes(ImageDraw.Draw(image), at, circle)
    return np.asarray(down(image)) / 255


def emblem_rika():
    """A cogwheel, for an engineer."""
    TEETH = 12

    def shapes(d, at, circle):
        outline = []
        for i in range(TEETH):
            for turn, radius in ((-0.30, 0.82), (-0.18, 0.97), (0.18, 0.97), (0.30, 0.82)):
                outline.append(at(radius, (i + turn) / TEETH))
        d.polygon(outline, fill=70)
        d.line(outline + outline[:2], fill=255, width=round(1.8 * SCALE), joint="curve")
        circle(d, 0.72, 1.2, 230)
        circle(d, 0.64, 0, 0)
        for i in range(6):  # spokes
            side = 0.012
            d.polygon([
                at(0.22, i / 6 - side * 2.2), at(0.68, i / 6 - side),
                at(0.68, i / 6 + side), at(0.22, i / 6 + side * 2.2),
            ], fill=150)
        circle(d, 0.27, 0, 90)
        circle(d, 0.27, 1.6, 255)
        circle(d, 0.12, 0, 0)
        circle(d, 0.12, 1.4, 255)
        for i in range(TEETH):  # rivets
            x, y = at(0.775, i / TEETH)
            r = 1.5 * SCALE
            d.ellipse((x - r, y - r, x + r, y + r), fill=255)

    return emblem(shapes)


def emblem_meira():
    """Three blades around a flower, inside a circle drawn with a brush."""
    def shapes(d, at, circle):
        # The brush starts wide and runs dry.
        steps = 240
        for i in range(steps):
            part = i / steps
            x, y = at(0.93 + 0.015 * math.sin(part * 9), part * 0.93)
            r = (0.4 + 2.4 * (1 - part) ** 0.7) * SCALE
            value = round(255 - 90 * part)
            d.ellipse((x - r, y - r, x + r, y + r), fill=value)
        for blade in range(3):
            edge, back = [], []
            for i in range(41):
                part = i / 40
                turn = blade / 3 + part * 0.36
                radius = 0.80 - 0.42 * part ** 1.5
                width = 0.105 * math.sin(math.pi * min(1, part * 0.92 + 0.08)) ** 0.8
                edge.append(at(radius, turn))
                back.append(at(radius - width, turn))
            d.polygon(edge + back[::-1], fill=110)
            d.line(edge, fill=255, width=round(1.7 * SCALE), joint="curve")
        for petal in range(5):
            turn = petal / 5 - 0.25
            d.polygon([
                at(0.05, turn), at(0.17, turn - 0.075), at(0.255, turn - 0.045),
                at(0.215, turn), at(0.255, turn + 0.045), at(0.17, turn + 0.075),
            ], fill=235)

    return emblem(shapes)


def emblem_stones():
    """Five linked crystals in a pentagon, for the Five Magic Stones."""
    def shapes(d, at, circle):
        c = 64 * SCALE
        ring_r = 0.64
        vertices = [at(ring_r, -0.25 + i / 5) for i in range(5)]
        circle(d, 0.92, 1.0, 160)
        circle(d, 0.86, 0.7, 110)
        # Outer pentagon and inner pentagram linking the five stones.
        d.line(vertices + [vertices[0]], fill=215, width=round(1.5 * SCALE), joint="curve")
        star = [vertices[(i * 2) % 5] for i in range(6)]
        d.line(star, fill=190, width=round(1.1 * SCALE), joint="curve")
        # A faceted crystal at each corner.
        for i in range(5):
            turn = -0.25 + i / 5
            cx, cy = at(ring_r, turn)
            ux = math.cos(turn * math.tau)
            uy = math.sin(turn * math.tau)
            px, py = -uy, ux

            def pt(along, across):
                return cx + (ux * along + px * across) * c, cy + (uy * along + py * across) * c

            outer = [pt(0.24, 0), pt(0.05, 0.13), pt(-0.18, 0.09), pt(-0.18, -0.09), pt(0.05, -0.13)]
            inner = [pt(0.13, 0), pt(0.02, 0.06), pt(-0.10, 0.04), pt(-0.10, -0.04), pt(0.02, -0.06)]
            d.polygon(outer, fill=90)
            d.polygon(inner, fill=210)
            d.line(outer + [outer[0]], fill=255, width=round(1.5 * SCALE), joint="curve")
            for a, b in zip(outer, inner):
                d.line([a, b], fill=235, width=round(0.9 * SCALE))
        # Central core diamond.
        core = [at(0.14, -0.25 + i / 5) for i in range(5)]
        d.polygon(core, fill=160)
        d.line(core + [core[0]], fill=255, width=round(1.2 * SCALE), joint="curve")

    return emblem(shapes)


def emblem_marisa():
    """A faceted five-pointed star with orbiting little stars, for Marisa."""
    def star_points(at, cx, cy, outer_r, inner_r, turn_offset, c):
        pts = []
        for i in range(10):
            turn = turn_offset + i / 10
            r = outer_r if (i % 2 == 0) else inner_r
            a = turn * math.tau
            pts.append((cx + math.cos(a) * r * c, cy + math.sin(a) * r * c))
        return pts

    def shapes(d, at, circle):
        c = 64 * SCALE
        circle(d, 0.94, 1.3, 190)
        circle(d, 0.87, 0.8, 130)
        # Main large five-pointed star.
        outer = star_points(at, c, c, 0.80, 0.34, -0.25, c)
        d.polygon(outer, fill=100)
        # Bright alternating facets radiating from the center.
        for i in range(5):
            tip = outer[i * 2]
            right = outer[i * 2 + 1]
            left = outer[(i * 2 - 1) % 10]
            d.polygon([(c, c), tip, right], fill=205)
            d.polygon([(c, c), left, tip], fill=135)
        d.line(outer + [outer[0]], fill=255, width=round(1.8 * SCALE), joint="curve")
        # Inner core pentagon ring.
        circle(d, 0.22, 0, 240)
        circle(d, 0.14, 0, 90)
        circle(d, 0.14, 1.2, 255)
        # Five smaller orbiting stars sitting in the outer gaps.
        for i in range(5):
            turn = -0.15 + i / 5
            sx, sy = at(0.68, turn)
            mini = star_points(at, sx, sy, 0.17, 0.07, turn, c)
            d.polygon(mini, fill=230)
            d.line(mini + [mini[0]], fill=255, width=round(1.1 * SCALE), joint="curve")

    return emblem(shapes)


def emblem_mima():
    """A crescent moon framed by arcane rings and star sparkles, for Mima."""
    def four_star(d, cx, cy, outer_r, inner_r, c, fill_v, edge_v):
        pts = []
        for i in range(8):
            a = -0.25 * math.tau + i * (math.tau / 8)
            r = outer_r if (i % 2 == 0) else inner_r
            pts.append((cx + math.cos(a) * r * c, cy + math.sin(a) * r * c))
        d.polygon(pts, fill=fill_v)
        d.line(pts + [pts[0]], fill=edge_v, width=round(1.0 * SCALE), joint="curve")

    def shapes(d, at, circle):
        c = 64 * SCALE
        circle(d, 0.94, 1.3, 190)
        circle(d, 0.86, 0.8, 125)
        for i in range(12):
            x0, y0 = at(0.86, i / 12)
            x1, y1 = at(0.94, i / 12)
            d.line([(x0, y0), (x1, y1)], fill=180, width=round(0.9 * SCALE))
        # Subtle inner spirit ring arcs.
        for start in (0.04, 0.37, 0.70):
            pts = [at(0.75, start + (i / 24) * 0.20) for i in range(25)]
            d.line(pts, fill=140, width=round(1.0 * SCALE), joint="curve")

        # Exact crescent from intersection of outer and offset inner circles.
        R = 0.62 * c
        r = 0.49 * c
        ox = 0.24 * c
        oy = -0.10 * c
        dist = math.hypot(ox, oy)
        base_a = math.atan2(oy, ox)
        cos_out = (R * R + dist * dist - r * r) / (2 * R * dist)
        half_out = math.acos(max(-1.0, min(1.0, cos_out)))
        # Outer arc: go the long way around opposite base_a.
        steps = 48
        out_start = base_a + half_out
        out_end = base_a + math.tau - half_out
        crescent = [
            (
                c + math.cos(out_start + (out_end - out_start) * i / steps) * R,
                c + math.sin(out_start + (out_end - out_start) * i / steps) * R,
            )
            for i in range(steps + 1)
        ]
        # Inner arc: go from the second intersection back to the first.
        p_end = crescent[-1]
        p_start = crescent[0]
        icx, icy = c + ox, c + oy
        in_start = math.atan2(p_end[1] - icy, p_end[0] - icx)
        in_end = math.atan2(p_start[1] - icy, p_start[0] - icx)
        sweep = (in_start - in_end) % math.tau
        for i in range(1, steps):
            a = in_start - sweep * i / steps
            crescent.append((icx + math.cos(a) * r, icy + math.sin(a) * r))
        d.polygon(crescent, fill=125)
        # Inner bright highlight rib inside the crescent body.
        rib_r = 0.56 * c
        rib = [
            (
                c + math.cos(out_start + 0.14 + (out_end - out_start - 0.28) * i / 36) * rib_r,
                c + math.sin(out_start + 0.14 + (out_end - out_start - 0.28) * i / 36) * rib_r,
            )
            for i in range(37)
        ]
        d.line(rib, fill=215, width=round(2.4 * SCALE), joint="curve")
        d.line(crescent + [crescent[0]], fill=255, width=round(1.9 * SCALE), joint="curve")

        # Four-pointed star sparkles inside the crook and near the outer rim.
        sx, sy = c + 0.22 * c, c - 0.08 * c
        four_star(d, sx, sy, 0.20, 0.05, c, 235, 255)
        for rad, turn, sz in ((0.44, -0.18, 0.11), (0.38, 0.07, 0.09), (0.64, -0.02, 0.08)):
            px, py = at(rad, turn)
            four_star(d, px, py, sz, sz * 0.28, c, 210, 255)

    return emblem(shapes)


def emblem_sigma():
    """An open mechanical eye inside double arcane rings, for Evil Eye Sigma."""
    def shapes(d, at, circle):
        c = 64 * SCALE
        circle(d, 0.94, 1.4, 195)
        circle(d, 0.86, 0.9, 130)
        # Subtle engineer compass ticks around the outer rim.
        for i in range(24):
            inner = 0.80 if (i % 6 == 0) else (0.83 if (i % 3 == 0) else 0.86)
            x0, y0 = at(inner, i / 24)
            x1, y1 = at(0.94, i / 24)
            d.line([(x0, y0), (x1, y1)], fill=200 if (i % 6 == 0) else 135,
                   width=round((1.4 if (i % 6 == 0) else 0.9) * SCALE))

        # Crisp almond eyelid contour.
        steps = 40
        eye_w = 0.78 * c
        eye_h = 0.39 * c
        upper, lower = [], []
        for i in range(steps + 1):
            t = (i / steps) * 2 - 1  # -1..1
            x = c + t * eye_w
            curve = (1 - t * t) ** 0.85
            upper.append((x, c - curve * eye_h))
            lower.append((x, c + curve * eye_h))
        almond = upper + lower[-2:0:-1]
        d.polygon(almond, fill=55)
        d.line(almond + [almond[0]], fill=255, width=round(2.0 * SCALE), joint="curve")

        # Slight outer brow/lash framing arcs.
        for sign in (-1, 1):
            arc = []
            for i in range(steps + 1):
                t = (i / steps) * 2 - 1
                x = c + t * (0.84 * c)
                curve = (1 - t * t) ** 0.8
                arc.append((x, c + sign * curve * (0.48 * c)))
            d.line(arc, fill=145, width=round(1.0 * SCALE), joint="curve")

        # Mechanical radial-spoked iris.
        circle(d, 0.32, 0, 125)
        circle(d, 0.32, 1.8, 250)
        circle(d, 0.25, 0.9, 175)
        for i in range(16):
            x0, y0 = at(0.14, i / 16)
            x1, y1 = at(0.31, i / 16)
            d.line([(x0, y0), (x1, y1)], fill=215, width=round(0.9 * SCALE))

        # Sharp vertical slit pupil.
        slit = [
            (c, c - 0.24 * c),
            (c + 0.068 * c, c - 0.08 * c),
            (c + 0.075 * c, c),
            (c + 0.068 * c, c + 0.08 * c),
            (c, c + 0.24 * c),
            (c - 0.068 * c, c + 0.08 * c),
            (c - 0.075 * c, c),
            (c - 0.068 * c, c - 0.08 * c),
        ]
        d.polygon(slit, fill=10)
        d.line(slit + [slit[0]], fill=240, width=round(1.1 * SCALE), joint="curve")

        # Specular highlight.
        hx, hy = c - 0.11 * c, c - 0.10 * c
        hr = 0.055 * c
        d.ellipse((hx - hr, hy - hr, hx + hr, hy + hr), fill=255)

    return emblem(shapes)


# Letters: three sizes in one 512x512 texture with 16 levels.

def fonts(mincho):
    """Letters are placed in quarters of a pixel, or the gaps between them would
    look uneven at these sizes. Every quarter has pictures of its own."""
    PHASES = 4
    ADVANCE_UNIT = 64
    exact = ImageFont.truetype(mincho, 1000)
    # Larger letters need fewer different pictures.
    faces = [("SMALL", 11.7, 4), ("MEDIUM", 16, 4), ("LARGE", 27, 2)]
    sheet = Image.new("L", (512, 512))
    x = y = 0
    lines = [
        "// Made by tools/art/make_assets.py.", "#pragma once", "",
        "#include <cstdint>", "",
        "struct Glyph { uint16_t u, v; uint8_t w, h; int8_t left, top; };",
        "constexpr int FONT_PHASES = %d; // positions within a pixel" % PHASES,
        "constexpr int FONT_ADVANCE_UNIT = %d; // of a pixel" % ADVANCE_UNIT,
        "struct Font {", "\tint line;", "\tuint8_t digit_advance; // in pixels",
        "\tuint16_t advances[95];", "\tGlyph glyphs[FONT_PHASES][95];", "};", "",
    ]
    for name, size, pictures in faces:
        font = ImageFont.truetype(mincho, size)
        # Line things up at the height of the capital letters.
        cap = font.getbbox("H")[1]
        advances = [
            exact.getlength(chr(code)) * size / 1000 for code in range(32, 127)
        ]
        # The typeface's own space is so narrow that words run together when small.
        advances[0] = max(advances[0], size * 0.37)
        phases = []
        row = 0
        for phase in range(pictures):
            glyphs = []
            for code in range(32, 127):
                letter = Image.new("L", (64, 64))
                ImageDraw.Draw(letter).text((16 + phase / pictures, 8), chr(code), 255, font)
                left, top, right, bottom = letter.getbbox() or (16, 8, 16, 8)
                w, h = right - left, bottom - top
                if x + w + 1 > 512:
                    x, y, row = 0, y + row + 1, 0
                assert y + h <= 512, "the letters do not fit"
                sheet.paste(letter.crop((left, top, right, bottom)), (x, y))
                glyphs.append((x, y, w, h, left - 16, top - 8 - cap))
                x += w + 1
                row = max(row, h)
            phases.append(glyphs)
        x, y = 0, y + row + 1
        digits = max(round(a) for a in advances[16:26])
        lines.append(f"constexpr Font FONT_{name} = {{")
        lines.append(f"\t{font.getbbox('H')[3] - cap}, {digits}, {{")
        units = [str(round(a * ADVANCE_UNIT)) for a in advances]
        lines += [f"\t\t{', '.join(units[i:i + 16])}," for i in range(0, 95, 16)]
        lines.append("\t}, {")
        for phase in range(PHASES):
            glyphs = phases[phase * pictures // PHASES]
            lines.append("\t\t{")
            lines += [f"\t\t\t{{ {', '.join(map(str, g))} }}," for g in glyphs]
            lines.append("\t\t},")
        lines += ["\t}", "};", ""]
    print("letters use", y, "of 512 rows")
    pixels = np.asarray(sheet).astype(int)
    levels = ((pixels + 8) // 17).astype(np.uint8)
    write("fonts.bin", swizzle(levels[:, ::2] | levels[:, 1::2] << 4))
    (OUT / "fonts.hpp").write_text("\n".join(lines), newline="\n")
    sheet.save(PREVIEW / "fonts.png")


# A picture with 256 colours: the panel beside the playfield.

def write_colors(name, image):
    """[image] becomes a palette of 256 colours, then 8-bit pixels."""
    quantized = image.convert("RGB").quantize(256, Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG)
    palette = (quantized.getpalette() + [0] * 768)[:768]
    words = np.array([
        0xFF000000 | palette[i * 3 + 2] << 16 | palette[i * 3 + 1] << 8 | palette[i * 3]
        for i in range(256)
    ], dtype="<u4")
    pixels = np.asarray(quantized).astype(np.uint8)
    stride = 256 if image.width <= 256 else 512
    padded = np.zeros((272, stride), np.uint8)
    padded[:, :image.width] = pixels
    padded[:, image.width:] = pixels[:, -1:]
    write(name, words.tobytes() + swizzle(padded))
    image.save(PREVIEW / name.replace(".bin", ".png"))


# Japanese cloth patterns. Each returns an image of [size], in the large scale.

def waves(size, base, line, radius=15):
    image = Image.new("RGB", size, base)
    d = ImageDraw.Draw(image)
    r = radius * SCALE
    for row in range(-1, size[1] * 2 // r + 3):
        for column in range(-1, size[0] // (2 * r) + 2):
            cx, cy = column * 2 * r + (r if row & 1 else 0), row * r // 2
            d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=base)
            for part in (1, 0.74, 0.48, 0.22):
                e = r * part
                d.ellipse((cx - e, cy - e, cx + e, cy + e), outline=line, width=SCALE)
    return image


def hemp_leaves(size, base, line, side=18):
    image = Image.new("RGB", size, base)
    d = ImageDraw.Draw(image)
    s = side * SCALE
    h = s * math.sqrt(3) / 2
    for row in range(-1, int(size[1] / h) + 2):
        for column in range(-2, size[0] // s + 2):
            x, y = column * s + (s / 2 if row & 1 else 0), row * h
            for triangle in (
                ((x, y), (x + s, y), (x + s / 2, y + h)),
                ((x + s, y), (x + s / 2, y + h), (x + 1.5 * s, y + h)),
            ):
                center = tuple(sum(p[i] for p in triangle) / 3 for i in (0, 1))
                d.line(triangle + (triangle[0],), fill=line, width=SCALE)
                for p in triangle:
                    d.line((p, center), fill=line, width=SCALE)
    return image


def blossoms(size, base, petals, core):
    image = Image.new("RGB", size, base)
    d = ImageDraw.Draw(image)
    random = np.random.default_rng(2)
    placed = []
    for _ in range(4000):
        r = random.uniform(8, 19) * SCALE
        cx, cy = random.uniform(0, size[0]), random.uniform(0, size[1])
        if any(math.hypot(cx - a, cy - b) < r + c for a, b, c in placed):
            continue
        placed.append((cx, cy, r))
        color, turn = petals[random.integers(len(petals))], random.uniform(0, 6)
        for i in range(5):
            a = turn + i * math.tau / 5
            outline = []
            for step in range(25):
                t = step / 24 * math.tau
                # A petal is an oval with a notch at its outer end.
                along = math.cos(t) * r * 0.5 + r * 0.56
                along -= r * 0.14 if min(t, math.tau - t) < 0.14 else 0
                across = math.sin(t) * r * 0.36
                outline.append((
                    cx + along * math.cos(a) - across * math.sin(a),
                    cy + along * math.sin(a) + across * math.cos(a),
                ))
            d.polygon(outline, fill=color)
        e = r * 0.12
        d.ellipse((cx - e, cy - e, cx + e, cy + e), fill=core)
    return image


def panel():
    """Clouds of patterned cloth on dark purple, in the original's colours."""
    size = (196 * SCALE, 272 * SCALE)
    image = Image.new("RGB", size, (44, 12, 56))

    def cloud(circles, pattern, edge):
        mask = Image.new("L", size)
        d = ImageDraw.Draw(mask)
        for cx, cy, r in circles:
            d.ellipse([v * SCALE for v in (cx - r, cy - r, cx + r, cy + r)], fill=255)
        image.paste(edge, (0, 0), mask.filter(ImageFilter.MaxFilter(SCALE + 1)))
        image.paste(pattern, (0, 0), mask)

    cloud(
        [(16, -10, 44), (66, 10, 40), (116, -8, 44)],
        waves(size, (120, 18, 44), (190, 90, 90)), (150, 60, 90),
    )
    cloud(
        [(206, 96, 50), (186, 146, 36)],
        blossoms(size, (70, 34, 116), [(130, 90, 170), (110, 70, 150)], (80, 40, 120)),
        (120, 70, 150),
    )
    cloud(
        [(6, 250, 60), (66, 276, 50), (126, 284, 46), (186, 262, 50)],
        hemp_leaves(size, (92, 24, 84), (150, 70, 130)), (180, 90, 140),
    )
    ImageDraw.Draw(image).rectangle((0, 0, 2 * SCALE - 1, size[1]), fill=(12, 0, 18))
    # Darker, so that the text stands out, and with the grain of cloth.
    pixels = np.asarray(down(image)).astype(float) * 0.65 + np.array((22, 2, 30)) * 0.35
    grain = np.random.default_rng(3).normal(0, 3, pixels.shape[:2])
    pixels = np.clip(pixels + grain[:, :, None], 0, 255)
    write_colors("panel.bin", Image.fromarray(pixels.astype(np.uint8)))


# Small colour pictures with see-through edges, 128x64.

def icons(inter):
    s = SCALE * 2
    image = Image.new("RGBA", (128 * s, 64 * s))
    d = ImageDraw.Draw(image)

    def orb(x, light, dark, rim):
        size, m = 16 * s, 0.5 * s
        left, right = x * s + m, x * s + size - m
        top, bottom = m, size - m
        half = (right - left) / 2
        cx = (left + right) / 2
        d.ellipse((left, top, right, bottom), fill=dark)
        d.pieslice((left, top, right, bottom), 90, 270, fill=light)
        d.ellipse((cx - half / 2, top, cx + half / 2, top + half), fill=light)
        d.ellipse((cx - half / 2, top + half, cx + half / 2, bottom), fill=dark)
        e = half / 5
        d.ellipse((cx - e, top + half / 2 - e, cx + e, top + half / 2 + e), fill=dark)
        d.ellipse((cx - e, top + half * 1.5 - e, cx + e, top + half * 1.5 + e), fill=light)
        d.ellipse((left, top, right, bottom), outline=rim, width=s)

    def charm(x, paper, ink, rim):
        left, right = (x + 3) * s, (x + 13) * s
        d.rectangle((left, 0.5 * s, right, 15.5 * s), fill=paper, outline=rim, width=s)
        cx = (x + 8) * s
        d.line([(cx, 3 * s), (cx, 13 * s)], fill=ink, width=round(1.4 * s))
        d.line([(cx - 3 * s, 4.5 * s), (cx + 3 * s, 4.5 * s)], fill=ink, width=round(1.2 * s))
        d.ellipse((cx - 2.6 * s, 7 * s, cx + 2.6 * s, 12.2 * s), outline=ink, width=round(1.1 * s))

    dim = (120, 60, 66, 110)
    orb(0, (255, 252, 244, 255), (206, 30, 44, 255), (255, 226, 160, 255))
    orb(16, (0, 0, 0, 60), (0, 0, 0, 110), dim)
    charm(32, PAPER + (255,), RED + (255,), GOLD + (255,))
    charm(48, (0, 0, 0, 90), (0, 0, 0, 60), dim)

    # The console's buttons, in the second row.
    body, rim = (30, 30, 38, 255), (176, 176, 190, 255)
    row = 16 * s
    line = round(1.7 * s)
    for x in (0, 16):
        d.ellipse(((x + 1) * s, row + s, (x + 15) * s, row + 15 * s), fill=body, outline=rim, width=s)
    for x0, x1 in ((5.2, 10.8), (10.8, 5.2)):
        d.line([(x0 * s, row + 5.2 * s), (x1 * s, row + 10.8 * s)], fill=(140, 180, 255, 255), width=line)
    d.ellipse((20.6 * s, row + 4.6 * s, 27.4 * s, row + 11.4 * s), outline=(255, 96, 112, 255), width=line)
    # Direction pad with left and right lit.
    for grow, color in ((1, rim), (0, body)):
        g = grow * s
        d.rectangle((37.5 * s - g, row + 2 * s - g, 42.5 * s + g, row + 14 * s + g), fill=color)
        d.rectangle((34 * s - g, row + 5.5 * s - g, 46 * s + g, row + 10.5 * s + g), fill=color)
    white = (255, 255, 255, 255)
    d.polygon([(35 * s, row + 8 * s), (38 * s, row + 6 * s), (38 * s, row + 10 * s)], fill=white)
    d.polygon([(45 * s, row + 8 * s), (42 * s, row + 6 * s), (42 * s, row + 10 * s)], fill=white)
    letters = ImageFont.truetype(inter, 9 * s)
    letters.set_variation_by_axes([14, 700])
    for x, w, name in ((48, 19, "L"), (68, 19, "R"), (88, 36, "START")):
        box = ((x + 1) * s, row + 2 * s, (x + w - 1) * s, row + 14 * s)
        d.rounded_rectangle(box, radius=(6 if w > 20 else 3) * s, fill=body, outline=rim, width=s)
        font = letters if w < 20 else ImageFont.truetype(inter, 8 * s)
        d.text(((x + w / 2) * s, row + 8 * s), name, white, font, "mm")
    small = image.resize((128, 64), Image.LANCZOS)
    pixels = np.asarray(small).copy()
    write("icons.bin", swizzle(pixels.reshape(64, 128 * 4)))
    small.save(PREVIEW / "icons.png")


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--effects":
        PREVIEW = Path(sys.argv[2]) if len(sys.argv) > 2 else OUT
        OUT.mkdir(exist_ok=True)
        effects()
        sys.exit(0)
    PREVIEW = Path(sys.argv[3]) if len(sys.argv) > 3 else OUT
    OUT.mkdir(exist_ok=True)
    effects()
    fonts(sys.argv[1])
    panel()
    icons(sys.argv[2])
