"""Puts screenshots from port/run_ppsspp.ps1 into one picture. Needs Pillow.

python contact_sheet.py NAME OUTPUT.png COLUMNS FIRST LAST
NAME is what was given to run_ppsspp.ps1. Two columns show the PSP's screen at twice its size.
"""

import sys
from pathlib import Path

from PIL import Image, ImageDraw

BUILD = Path(__file__).resolve().parents[2] / "port" / "build"
WINDOW_EDGE = 8
VIEW_H = 544

name, output, columns, first, last = sys.argv[1:]
columns = int(columns)
shots = []
for number in range(int(first), int(last) + 1):
    path = BUILD / f"{name}{number}.png"
    if not path.exists():
        break
    shot = Image.open(path).convert("RGB")
    bottom = shot.height - WINDOW_EDGE
    shot = shot.crop((WINDOW_EDGE, bottom - VIEW_H, shot.width - WINDOW_EDGE, bottom))
    if columns > 2:
        shot = shot.resize((480, 272))
    shots.append((number, shot))
w, h = shots[0][1].size
sheet = Image.new("RGB", (columns * (w + 4), -(-len(shots) // columns) * (h + 4)))
draw = ImageDraw.Draw(sheet)
for i, (number, shot) in enumerate(shots):
    x, y = i % columns * (w + 4), i // columns * (h + 4)
    sheet.paste(shot, (x, y))
    draw.text((x + 3, y + 3), str(number), fill=(0, 255, 0))
sheet.save(output)
