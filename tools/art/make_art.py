"""Makes the pictures that show the game's logo and cover art.

The results go to port/art, which is not part of the repository: the logo and
the cover art belong to Team Shanghai Alice. Without them the program still
builds, with a plain title. Sources, both uploaded to SteamGridDB by Julia:

  port/art/source/logo30721.png   https://www.steamgriddb.com/logo/30721
  port/art/source/hero27585.png   https://www.steamgriddb.com/hero/27585
"""

import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

sys.path.insert(0, str(Path(__file__).parent))
from make_assets import GOLD, SCALE, down, lacquer, rope, shide, swizzle, torii

ART = Path(__file__).resolve().parents[2] / "port" / "art"


def cover():
    """The characters without the white paper around them."""
    image = Image.open(ART / "source" / "hero27585.png").convert("RGB")
    dark = image.convert("L").point(lambda v: 255 if v < 236 else 0)
    image = image.crop(dark.getbbox())
    image.thumbnail((1400, 1400), Image.LANCZOS)
    border = 8
    page = Image.new("RGB", (image.width + 2 * border, image.height + 2 * border), (255, 255, 255))
    page.paste(image, (border, border))
    outside = page.convert("L").point(lambda v: 255 if v > 226 else 0)
    ImageDraw.floodfill(outside, (0, 0), 128)
    mask = outside.point(lambda v: 0 if v == 128 else 255)
    # Small leftovers of the paper disappear, the outline becomes smooth.
    mask = mask.filter(ImageFilter.MedianFilter(9))
    page.putalpha(mask.filter(ImageFilter.GaussianBlur(1.2)))
    return page


def fit(image, width=None, height=None):
    factor = width / image.width if width else height / image.height
    size = round(image.width * factor), round(image.height * factor)
    # Scaled with premultiplied colours, so that hidden ones stay hidden.
    return image.convert("RGBa").resize(size, Image.LANCZOS).convert("RGBA")


def halo(image, color, grow, blur, strength):
    """A soft edge around a picture, for a busy background."""
    pad = grow + 3 * blur
    alpha = Image.new("L", (image.width + 2 * pad, image.height + 2 * pad))
    alpha.paste(image.getchannel("A"), (pad, pad))
    alpha = alpha.filter(ImageFilter.MaxFilter(2 * grow + 1)).filter(ImageFilter.GaussianBlur(blur))
    alpha = alpha.point(lambda v: min(255, round(v * strength)))
    result = Image.new("RGBA", alpha.size, color + (0,))
    result.putalpha(alpha)
    result.alpha_composite(image, (pad, pad))
    return result, pad


def outlined(logo, blur):
    """The logo was made for white paper, so it gets a pale edge, then a shadow."""
    pale, first = halo(logo, (255, 246, 226), 1, 1, 2.6)
    dark, second = halo(pale, (30, 2, 10), 1, blur, 1.6)
    return dark, first + second


def place(target, item, x, y):
    picture, pad = item
    layer = Image.new("RGBA", target.size)
    layer.paste(picture, (x - pad, y - pad))
    return Image.alpha_composite(target, layer)


def background(people, logo):
    s = SCALE
    image = lacquer(480, 272, (120, 22, 34), (22, 8, 26))
    d = ImageDraw.Draw(image)
    d.ellipse((262 * s, 44 * s, 490 * s, 272 * s), fill=(214, 60, 52))
    torii(d, 376, 286, 230, (74, 14, 26), s)
    for i in range(11):
        shide(d, (20 + i * 44) * s, 12 * s, s, i & 1)
    rope(d, 480 * s, 4 * s, s)
    image = down(image).convert("RGBA")
    figures = fit(people, height=204)
    image = place(image, halo(figures, (255, 250, 238), 1, 1, 1.0), 474 - figures.width, 70)
    title = fit(logo, width=236)
    image = place(image, outlined(title, 2), 14, 36)
    return image.convert("RGB")


def icon(people, logo):
    s = SCALE
    image = lacquer(144, 80, (150, 28, 38), (44, 8, 26))
    d = ImageDraw.Draw(image)
    d.ellipse((34 * s, -4 * s, 110 * s, 72 * s), fill=(222, 70, 56))
    image = down(image).convert("RGBA")
    figures = fit(people, height=92)
    image = place(image, halo(figures, (255, 250, 238), 1, 1, 1.0), (144 - figures.width) // 2, 1)
    title = fit(logo, width=136)
    image = place(image, outlined(title, 1), 4, 45)
    ImageDraw.Draw(image).rectangle((0, 0, 143, 79), outline=GOLD)
    return image.convert("RGB")


def main():
    people = cover()
    logo = Image.open(ART / "source" / "logo30721.png").convert("RGBA")
    logo = logo.crop(logo.getchannel("A").getbbox())
    background(people, logo).save(ART / "PIC1.PNG", optimize=True)
    icon(people, logo).save(ART / "ICON0.PNG", optimize=True)
    # In the game: 256x64 pixels with 32 bits each.
    title, pad = outlined(fit(logo, width=232), 1)
    texture = Image.new("RGBA", (256, 64))
    texture.paste(title.crop((0, 0, min(256, title.width), min(64, title.height))))
    (ART / "logo.bin").write_bytes(swizzle(np.asarray(texture).reshape(64, 1024)))
    print("logo", title.size, "pad", pad)


if __name__ == "__main__":
    main()
