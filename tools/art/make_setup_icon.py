"""Draws the setup program's icon: a yin-yang orb in the port's colours."""

from pathlib import Path

from PIL import Image, ImageDraw

SIZE, SCALE = 128, 8
LIGHT, DARK, EDGE = (255, 248, 255, 255), (122, 53, 184, 255), (255, 228, 92, 255)
TARGET = Path(__file__).parents[1] / "converter" / "th02convert" / "assets"

side = SIZE * SCALE
picture = Image.new("RGBA", (side, side))
draw = ImageDraw.Draw(picture)
center = side / 2


def disc(x, y, radius, color):
    draw.ellipse((x - radius, y - radius, x + radius, y + radius), fill=color)


radius = side * 0.44
disc(center, center, side * 0.49, EDGE)
disc(center, center, radius, LIGHT)
draw.pieslice(
    (center - radius, center - radius, center + radius, center + radius), -90, 90, fill=DARK
)
for direction, body, eye in ((-1, LIGHT, DARK), (1, DARK, LIGHT)):
    y = center + direction * radius / 2
    disc(center, y, radius / 2, body)
    disc(center, y, radius / 7, eye)
large = picture.rotate(25, Image.Resampling.BICUBIC)
picture = large.resize((SIZE, SIZE), Image.Resampling.LANCZOS)
# The window's header, on screens set to 100, 125, 150 and 200%.
for n in (56, 70, 84, 112):
    large.resize((n, n), Image.Resampling.LANCZOS).save(TARGET / f"orb{n}.png")
picture.save(TARGET / "icon.png")
picture.save(TARGET / "icon.ico", sizes=[(n, n) for n in (16, 32, 48, 64, 128)])
