"""Makes the moving icon for the console's own menu.

  python make_icon_video.py [preview.png]

The view starts on the still icon, visits Reimu, Marisa and Mima, and returns, so
that the loop has no seam. Petals fall and light crosses the logo. The result is
port/art/ICON1.PMF, which is not part of the repository: see make_art.py. It needs
ffmpeg with libx264.
"""

import math
import random
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

sys.path.insert(0, str(Path(__file__).parent))
import pmf
from make_art import ART, cover, fit, halo

WIDTH, HEIGHT = 144, 80
FRAMES = 240
# The console ignores its menu's music and moving icon above about 500 KB together.
SIZE_MAX = 500_000

# Where the view rests: a point of the cover, its place in the icon, and the scale.
# The first one is the still icon.
STILL = 92 / 1047
STOPS = (
    ((513, 0), (72, 1), STILL),
    ((490, 262), (72, 25), 0.150),
    ((290, 690), (72, 25), 0.150),
    ((838, 250), (72, 25), 0.150),
)
REST = 26
TRAVEL = FRAMES // len(STOPS) - REST

PETALS = 11
PETAL_COLORS = ((250, 160, 190), (255, 190, 210), (244, 136, 172))
DETAIL = 4


def ease(t):
    return t * t * t * (t * (6 * t - 15) + 10)


def view(frame):
    """Left, top and scale of the cover art."""
    stop, step = divmod(frame, REST + TRAVEL)
    # Half of the first rest is at the end of the loop, where it is not noticed.
    t = ease(max(0, step - REST) / TRAVEL)
    boxes = []
    for (x, y), (at_x, at_y), scale in (STOPS[stop], STOPS[(stop + 1) % len(STOPS)]):
        boxes.append((x - at_x / scale, y - at_y / scale, WIDTH / scale))
    left, top, width = (a + (b - a) * t for a, b in zip(*boxes))
    return left, top, WIDTH / width


def figures(people, frame):
    left, top, scale = view(frame)
    # Averaged from a larger picture, so that slow movement stays smooth.
    size = WIDTH * DETAIL, HEIGHT * DETAIL
    step = 1 / (scale * DETAIL)
    image = people.transform(
        size, Image.AFFINE, (step, 0, left, 0, step, top), Image.BICUBIC,
    )
    return image.resize((WIDTH, HEIGHT), Image.LANCZOS).convert("RGBA")


def make_petals():
    chance = random.Random(2)
    return [
        (
            chance.random() * WIDTH, chance.random(), chance.choice((1, 1, 2)),
            chance.random() * math.tau, chance.uniform(2.0, 3.2), chance.choice(PETAL_COLORS),
        )
        for _ in range(PETALS)
    ]


def draw_petals(image, petals, frame):
    layer = Image.new("RGBA", (WIDTH * DETAIL, HEIGHT * DETAIL), (255, 170, 195, 0))
    draw = ImageDraw.Draw(layer)
    t = frame / FRAMES
    for x, start, speed, phase, size, color in petals:
        # Whole turns and falls per loop, so that the end meets the start.
        fall = (start + speed * t) % 1
        at_x = x - 14 * fall + 5 * math.sin(math.tau * 2 * t + phase)
        at_y = -6 + (HEIGHT + 12) * fall
        turn = math.tau * speed * t + phase
        thin = 0.35 + 0.65 * abs(math.cos(math.tau * 2 * t + phase))
        points = []
        for i in range(16):
            a = math.tau * i / 16
            u = size * math.cos(a) * (0.82 if i == 0 else 1)
            v = size * 0.62 * thin * math.sin(a)
            points.append((
                (at_x + u * math.cos(turn) - v * math.sin(turn)) * DETAIL,
                (at_y + u * math.sin(turn) + v * math.cos(turn)) * DETAIL,
            ))
        draw.polygon(points, fill=color + (235,))
    image.alpha_composite(layer.convert("RGBa").resize(image.size, Image.LANCZOS).convert("RGBA"))


def light(shape, frame):
    """A band of light that crosses the logo once, while the view rests on the icon."""
    band = Image.new("L", shape.size, 0)
    x = -20 + (shape.width + 40) * (frame - 2) / 34
    if frame < 38:
        height = shape.height
        ImageDraw.Draw(band).polygon(
            [(x + 6, 0), (x + 18, 0), (x + 8, height), (x - 4, height)], fill=120)
        band = band.filter(ImageFilter.GaussianBlur(2))
    return ImageChops.multiply(band, shape)


def frames():
    # Premultiplied colours, so that hidden ones stay hidden.
    people = cover().convert("RGBa")
    logo = Image.open(ART / "source" / "logo30721.png").convert("RGBA")
    logo = fit(logo.crop(logo.getchannel("A").getbbox()), width=136)
    title, pad = halo(logo, (255, 255, 255), 1, 1, 2.0)
    fade = np.clip((np.arange(HEIGHT) - 40) / 20, 0, 1)[:, None].repeat(WIDTH, 1)
    paper = Image.new("RGBA", (WIDTH, HEIGHT), (255, 255, 255, 0))
    paper.putalpha(Image.fromarray((fade * 255).astype(np.uint8)))
    petals = make_petals()
    for frame in range(FRAMES):
        image = Image.new("RGBA", (WIDTH, HEIGHT), (255, 255, 255, 255))
        # Behind the figures: on a face, a petal looks like a blush.
        draw_petals(image, petals, frame)
        image.alpha_composite(figures(people, frame))
        image.alpha_composite(paper)
        layer = Image.new("RGBA", image.size)
        layer.paste(title, (4 - pad, 45 - pad))
        image.alpha_composite(layer)
        image.paste((255, 255, 255), (4, 45), light(logo.getchannel("A"), frame))
        yield image.convert("RGB")


def main():
    pictures = list(frames())
    room = SIZE_MAX - (ART / "SND0.AT3").stat().st_size
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder) / "icon.mkv"
        subprocess.run(
            ["ffmpeg", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s",
             f"{WIDTH}x{HEIGHT}", "-r", "30000/1001", "-i", "-", "-c:v", "ffv1", source],
            input=b"".join(p.tobytes() for p in pictures), check=True,
        )
        video, rate = pmf.make(source, Path(folder), room)
        (ART / "ICON1.PMF").write_bytes(video)
        print(f"ICON1.PMF: {len(video)} bytes of {room}, {FRAMES} frames, {rate} kbit/s")
        if len(sys.argv) > 1:
            pmf.preview(video, Path(folder), sys.argv[1])


if __name__ == "__main__":
    main()
