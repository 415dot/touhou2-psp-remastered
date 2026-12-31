"""Cuts DotGothic16 down to the letters the setup window needs, and copies their pixels.

Usage: make_setup_font.py DotGothic16-Regular.ttf
The font is on Google Fonts, under the SIL Open Font License 1.1. Needs fonttools and Pillow.
"""

import json
import sys
from pathlib import Path

from fontTools import subset, ttLib
from PIL import Image, ImageDraw, ImageFont

ASSETS = Path(__file__).parents[1] / "converter" / "th02convert" / "assets"
LETTERS = [*range(0x20, 0x7F), 0xA9, 0xB7, 0x2026]
SIZE = 16

font = ttLib.TTFont(sys.argv[1])
options = subset.Options()
options.name_IDs = ["*"]
subsetter = subset.Subsetter(options)
subsetter.populate(unicodes=LETTERS)
subsetter.subset(font)
font.save(ASSETS / "DotGothic16-Latin.ttf")

# Windows blurs the font even at its own size, so the window draws these instead.
drawn = ImageFont.truetype(ASSETS / "DotGothic16-Latin.ttf", SIZE)
pixels = {}
for letter in map(chr, LETTERS):
    width = round(drawn.getlength(letter))
    picture = Image.new("1", (width, SIZE))
    ImageDraw.Draw(picture).text((0, SIZE - 2), letter, fill=1, font=drawn, anchor="ls")
    pixels[letter] = [
        "".join("X" if picture.getpixel((x, y)) else "." for x in range(width))
        for y in range(SIZE)
    ]
(ASSETS / "pixels.json").write_text(json.dumps(pixels, separators=(",", ":")), "utf-8")
