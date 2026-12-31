"""Draws the port's own textures: effects, letters and the shrine-style HUD.

Needs Pillow and numpy, and the two fonts named below (both SIL OFL 1.1). The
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


# Effects: one 256x256 texture that only holds brightness.

def effects():
    sheet = np.zeros((256, 256))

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
    write("effects.bin", swizzle((sheet * 255).round().astype(np.uint8)))
    Image.fromarray((sheet * 255).astype(np.uint8)).save(PREVIEW / "effects.png")


# Letters: three sizes in one 512x256 texture with 16 levels.

def fonts(mincho, inter):
    small = ImageFont.truetype(inter, 11)
    small.set_variation_by_axes([14, 600])
    faces = [
        ("SMALL", small),
        ("MEDIUM", ImageFont.truetype(mincho, 16)),
        ("LARGE", ImageFont.truetype(mincho, 27)),
    ]
    sheet = Image.new("L", (512, 256))
    d = ImageDraw.Draw(sheet)
    x = y = 0
    lines = [
        "// Made by tools/art/make_assets.py.", "#pragma once", "",
        "#include <cstdint>", "",
        "struct Glyph { uint16_t u; uint8_t v, w, h; int8_t left, top; uint8_t advance; };",
        "struct Font { int line; uint8_t digit_advance; Glyph glyphs[95]; };", "",
    ]
    for name, font in faces:
        ascent, descent = font.getmetrics()
        glyphs = []
        row = 0
        for code in range(32, 127):
            c = chr(code)
            left, top, right, bottom = font.getbbox(c)
            w, h = max(0, right - left), max(0, bottom - top)
            if x + w + 1 > 512:
                x, y, row = 0, y + row + 1, 0
            assert y + h <= 256, "the letters do not fit"
            d.text((x - left, y - top), c, 255, font)
            glyphs.append((x, y, w, h, left, top, round(font.getlength(c))))
            x += w + 1
            row = max(row, h)
        x, y = 0, y + row + 1
        # Line things up at the height of the capital letters.
        cap = font.getbbox("H")[1]
        digits = max(g[6] for g in glyphs[16:26])
        lines.append(f"constexpr Font FONT_{name} = {{ {font.getbbox('H')[3] - cap}, {digits}, {{")
        lines += [
            f"\t{{ {u}, {v}, {w}, {h}, {l}, {t - cap}, {a} }}," for u, v, w, h, l, t, a in glyphs
        ]
        lines += ["} };", ""]
    print("letters use", y, "of 256 rows")
    pixels = np.asarray(sheet).astype(int)
    levels = ((pixels + 8) // 17).astype(np.uint8)
    write("fonts.bin", swizzle(levels[:, ::2] | levels[:, 1::2] << 4))
    (OUT / "fonts.hpp").write_text("\n".join(lines), newline="\n")
    sheet.save(PREVIEW / "fonts.png")


# Pictures with 256 colours: the panel beside the playfield and menu background.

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


def lacquer(w, h, top, bottom):
    """A dark gradient with a faint pattern of waves."""
    s = SCALE
    ramp = np.linspace(0, 1, h * s)[:, None, None]
    pixels = np.array(top) * (1 - ramp) + np.array(bottom) * ramp
    image = Image.fromarray(np.broadcast_to(pixels, (h * s, w * s, 3)).astype(np.uint8))
    waves = Image.new("L", image.size)
    d = ImageDraw.Draw(waves)
    r = 12 * s
    for row in range(-1, h * s // (r // 2) + 3):
        for column in range(-1, w * s // (2 * r) + 2):
            cx = column * 2 * r + (r if row & 1 else 0)
            cy = row * r // 2
            d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=0)
            for ring in (1, 0.72, 0.44):
                e = r * ring
                d.ellipse((cx - e, cy - e, cx + e, cy + e), outline=26, width=s)
    image.paste(Image.new("RGB", image.size, GOLD), (0, 0), waves)
    return image


def shide(d, x, y, s, flip):
    """A folded paper streamer. [x], [y] is where it hangs."""
    w, step, slant = 7 * s, 8 * s, 3 * s
    side = -1 if flip else 1
    for i in range(3):
        left = x + side * i * 4 * s
        top = y + i * step
        points = [
            (left, top), (left + side * w, top + slant),
            (left + side * w, top + slant + step), (left, top + step),
        ]
        d.polygon([(px + s, py + s) for px, py in points], fill=(20, 4, 8))
        d.polygon(points, fill=(255, 252, 244) if i % 2 == 0 else (222, 214, 204))


def rope(d, width, y, s):
    thick = 9 * s
    d.rectangle((0, y + thick * 0.7, width, y + thick * 1.25), fill=(20, 4, 8))
    for x in range(-thick, width + thick, 6 * s):
        d.polygon([
            (x, y + thick), (x + 5 * s, y + thick), (x + 11 * s, y), (x + 6 * s, y)
        ], fill=(226, 200, 142))
        d.line([(x + 5 * s, y + thick), (x + 11 * s, y)], fill=(140, 104, 58), width=s)


def slip(image, box, s):
    """A paper charm that a number is written on."""
    left, top, right, bottom = (v * s for v in box)
    shadow = Image.new("L", image.size)
    ImageDraw.Draw(shadow).rectangle((left + 2 * s, top + 2 * s, right + 2 * s, bottom + 2 * s), fill=150)
    image.paste((10, 2, 6), (0, 0), shadow.filter(ImageFilter.GaussianBlur(2 * s)))
    d = ImageDraw.Draw(image)
    d.rectangle((left, top, right, bottom), fill=PAPER)
    d.rectangle((left + 2 * s, top + 2 * s, right - 2 * s, bottom - 2 * s), outline=RED, width=s)
    d.rectangle((left, top, left + 5 * s, bottom), fill=RED)


def torii(d, cx, bottom, size, color, s):
    """A shrine gate, [size] pixels wide."""
    u = size * s / 20
    cx, bottom = cx * s, bottom * s
    d.polygon([  # roof beam with raised ends
        (cx - 11 * u, bottom - 17 * u), (cx + 11 * u, bottom - 17 * u),
        (cx + 10 * u, bottom - 14.6 * u), (cx - 10 * u, bottom - 14.6 * u),
    ], fill=color)
    d.rectangle((cx - 8.4 * u, bottom - 11.6 * u, cx + 8.4 * u, bottom - 10.2 * u), fill=color)
    d.rectangle((cx - 0.9 * u, bottom - 14.6 * u, cx + 0.9 * u, bottom - 11.6 * u), fill=color)
    for side in (-1, 1):
        d.polygon([
            (cx + side * 5.2 * u, bottom - 14.6 * u), (cx + side * 6.7 * u, bottom - 14.6 * u),
            (cx + side * 7.7 * u, bottom), (cx + side * 5.9 * u, bottom),
        ], fill=color)


def panel():
    s = SCALE
    image = lacquer(196, 272, (96, 16, 28), (30, 8, 22))
    d = ImageDraw.Draw(image)
    torii(d, 98, 276, 74, (112, 24, 34), s)
    d.rectangle((0, 0, 1 * s, 272 * s), fill=(18, 4, 10))
    d.rectangle((2 * s, 0, 4 * s - 1, 272 * s), fill=GOLD)
    d.rectangle((6 * s, 0, 7 * s - 1, 272 * s), fill=(150, 108, 52))
    for i, x in enumerate((38, 82, 126, 170)):
        shide(d, x * s, 12 * s, s, i & 1)
    rope(d, 196 * s, 4 * s, s)
    slip(image, (16, 42, 186, 76), s)
    slip(image, (16, 84, 186, 118), s)
    write_colors("panel.bin", down(image))


def menu():
    """The left part of the title screen and the background of its pages."""
    s = SCALE
    image = lacquer(480, 272, (104, 18, 30), (26, 8, 24))
    d = ImageDraw.Draw(image)
    torii(d, 392, 282, 190, (124, 26, 36), s)
    for i in range(11):
        shide(d, (20 + i * 44) * s, 12 * s, s, i & 1)
    rope(d, 480 * s, 4 * s, s)
    d.rectangle((0, 268 * s, 480 * s, 269 * s), fill=GOLD)
    write_colors("menu.bin", down(image))


# Small colour pictures with see-through edges, 128x64.

def icons():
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
    # A frame corner and the pointer beside menu entries.
    d.polygon([(66 * s, 2 * s), (78 * s, 8 * s), (66 * s, 14 * s), (69 * s, 8 * s)], fill=GOLD + (255,))
    small = image.resize((128, 64), Image.LANCZOS)
    pixels = np.asarray(small).copy()
    write("icons.bin", swizzle(pixels.reshape(64, 128 * 4)))
    small.save(PREVIEW / "icons.png")


if __name__ == "__main__":
    PREVIEW = Path(sys.argv[3]) if len(sys.argv) > 3 else OUT
    OUT.mkdir(exist_ok=True)
    effects()
    fonts(sys.argv[1], sys.argv[2])
    panel()
    menu()
    icons()
