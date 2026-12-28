#!/usr/bin/env python3
"""Draws the UI sprites, the handheld and the stand-in box. Needs Pillow only.

UI sprites are white: the app tints them. Colours live in source/presentation/theme.hpp.
"""
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ASSETS = Path(__file__).resolve().parents[2] / "assets"
SS = 16  # supersampling
DENSITY = 2  # texels per screen pixel; the canvas draws everything at half size
WHITE = (255, 255, 255, 255)


def shrink(image, size):
    # Reduce only the alpha of flat art, so edges do not pick up dark fringes.
    small = image.resize(size, Image.LANCZOS)
    solid = Image.new("RGBA", size, WHITE)
    if image.getcolors(4) and all(c[1][3] == 0 or c[1][:3] == (255, 255, 255) for c in image.getcolors(4)):
        solid.putalpha(small.getchannel("A"))
        return solid
    return small


def sprite(name, w, h, paint):
    image = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
    paint(ImageDraw.Draw(image), SS)
    shrink(image, (w * DENSITY, h * DENSITY)).save(ASSETS / "ui" / f"{name}.png")


def corner(r):
    sprite(f"corner{r}", r, r, lambda d, s: d.ellipse([0, 0, 2 * r * s - 1, 2 * r * s - 1], fill=WHITE))


def star(filled):
    def paint(d, s):
        def ring(scale):
            return [((7.5 + scale * (7.2 if i % 2 == 0 else 3.2) * math.sin(i * math.pi / 5)) * s,
                     (8 - scale * (7.2 if i % 2 == 0 else 3.2) * math.cos(i * math.pi / 5)) * s) for i in range(10)]
        d.polygon(ring(1), fill=WHITE)
        if not filled:
            d.polygon(ring(0.58), fill=(0, 0, 0, 0))
    return paint



def gear(d, s):
    def ring(outer, inner):
        points = []
        for tooth in range(8):
            for angle, radius in ((-12, inner), (-9, outer), (9, outer), (12, inner)):
                a = math.radians(tooth * 45 + angle)
                points.append(((9 + radius * math.sin(a)) * s, (9 - radius * math.cos(a)) * s))
        return points
    d.polygon(ring(8.8, 6.4), fill=WHITE)
    d.ellipse([6.2 * s, 6.2 * s, 11.8 * s, 11.8 * s], fill=(0, 0, 0, 0))


# TRINITY under the screen of the handheld, one character per pixel.
BEZEL = ("### ##. # #..# # ### # #", ".#. # # # ##.# # .#. # #", ".#. ##. # #.## # .#. .#.", ".#. # # # #..# # .#. .#.", ".#. # # # #..# # .#. .#.")


def handheld():
    """The owner's pixel art with the unreadable strokes under the screen replaced by the name."""
    image = Image.open(ASSETS / "branding/gba-original.png").convert("RGBA")
    d = ImageDraw.Draw(image)
    d.rectangle([52, 69, 101, 76], fill=(42, 45, 45, 255))
    width = len(BEZEL[0])
    for y, row in enumerate(BEZEL):
        for x, dot in enumerate(row):
            if dot == "#":
                image.putpixel((78 - width // 2 + x, 71 + y), (213, 215, 215, 255))
    return image


def key(letter):
    """A button letter centred by its ink in 18 x 18. Text drawn by the font sits by its spacing, and looks off."""
    def paint(d, s):
        font = ImageFont.truetype(str(ASSETS / "fonts/Figtree-Bold.ttf"), round(12.5 * s))
        x0, y0, x1, y1 = font.getbbox(letter)
        d.text((9 * s - (x0 + x1) / 2, 9 * s - (y0 + y1) / 2), letter, font=font, fill=WHITE)
    return paint


def wordmark(d, s):
    font = ImageFont.truetype(str(ASSETS / "fonts/Oxanium.ttf"), 17 * s)
    font.set_variation_by_axes([700])
    x = 0
    for letter in "TRINITY":
        d.text((x, 13 * s), letter, font=font, fill=WHITE, anchor="ls")
        x += d.textlength(letter, font=font) + 1.1 * s


def slashes(d, s):
    for i in range(3):
        x = i * 8
        d.polygon([(x * s, 10 * s), ((x + 6) * s, 0), ((x + 10.5) * s, 0), ((x + 4.5) * s, 10 * s)], fill=WHITE)


def lettering(text, font, width, height, fill, lean=0.0):
    """A line of text stretched to exactly width x height, optionally leaning, turned to read upwards."""
    x0, y0, x1, y1 = font.getbbox(text)
    line = Image.new("RGBA", (x1 - x0, y1 - y0))
    ImageDraw.Draw(line).text((-x0, -y0), text, font=font, fill=fill)
    if lean:
        extra = round(line.height * lean)
        line = line.transform((line.width + extra, line.height), Image.AFFINE, (1, lean, -extra, 0, 1, 0), Image.BICUBIC)
    return line.resize((width, height), Image.LANCZOS).rotate(90, expand=True)


K = 2  # boxes are drawn at 1024, with sizes in 512ths of the box


def blank_art():
    """What fills a box without a picture, to the right of its spine."""
    k = K
    size = 512 * k
    image = Image.new("RGBA", (size, size))
    d = ImageDraw.Draw(image)
    for y in range(size):
        t = y / size
        d.line([(0, y), (size, y)], fill=tuple(round(a + (b - a) * t) for a, b in zip((86, 97, 176), (42, 47, 98))) + (255,))

    toy = handheld()
    shape = Image.new("RGBA", toy.size, (155, 168, 242, 0))
    shape.putalpha(toy.getchannel("A").point(lambda v: v * 60 // 255))
    screen = ImageDraw.Draw(shape)
    screen.rounded_rectangle([38, 13, 117, 78], 8, fill=(30, 34, 68, 120))
    screen.rectangle([44, 19, 111, 64], fill=(155, 168, 242, 70))
    ink = (30, 34, 68, 120)
    for box in ([18, 31, 23, 50], [11, 38, 17, 43], [24, 38, 30, 43], [122, 38, 132, 48], [137, 33, 147, 43]):
        (screen.rectangle if box[0] < 100 else screen.ellipse)(box, fill=ink)
    shape = shape.resize((312 * k, 180 * k), Image.NEAREST)
    centre = (118 + 512) // 2 * k
    image.alpha_composite(shape, (centre - shape.width // 2, 128 * k))
    font = ImageFont.truetype(str(ASSETS / "fonts/Figtree-Bold.ttf"), 50 * k)
    d.text((centre, 372 * k), "SEM CAPA", font=font, fill=(220, 227, 234, 255), anchor="mm")
    return image


def spine_edge():
    """Right edge of the spine of a GBA box, which bulges in the middle: (x, y) for each row."""
    size = 512 * K
    return [(round((104 + 14 * math.sin(math.pi * y / size)) * K), y) for y in range(size)]


def spine_shadow(image, edge):
    shade = Image.new("L", image.size)
    ImageDraw.Draw(shade).polygon([(0, 0)] + [(x + 9 * K, y) for x, y in edge] + [(0, image.height)], fill=150)
    image.paste((14, 20, 30), mask=shade.filter(ImageFilter.GaussianBlur(5 * K)))


def stand_in():
    """Front of a box for games without a picture: the layout of a GBA box, drawn here in plain fonts, with no art."""
    k, image, edge = K, blank_art(), spine_edge()
    size = image.height
    spine_shadow(image, edge)
    d = ImageDraw.Draw(image)
    for x, y in edge:
        t = min(1, max(0, (y / size - 0.25) / 0.45))
        d.line([(0, y), (x, y)], fill=tuple(round(a + (b - a) * t) for a, b in zip((240, 243, 246), (128, 140, 149))) + (255,))
        d.line([(x - 5 * k, y), (x, y)], fill=tuple(round(a + (b - a) * t) for a, b in zip((176, 186, 196), (92, 103, 112))) + (255,))

    wide = ImageFont.truetype(str(ASSETS / "fonts/Oxanium.ttf"), 90 * k)
    wide.set_variation_by_axes([800])
    image.alpha_composite(lettering("ADVANCE", wide, 214 * k, 30 * k, (20, 24, 30, 255)), (38 * k, 52 * k))
    bold = ImageFont.truetype(str(ASSETS / "fonts/Figtree-Bold.ttf"), 90 * k)
    white = lettering("GAME BOY", bold, 218 * k, 36 * k, (250, 251, 252, 255), 0.12)
    dark = Image.new("RGBA", white.size, (50, 60, 70, 0))
    dark.putalpha(white.getchannel("A"))
    image.alpha_composite(dark, (35 * k, 280 * k))
    image.alpha_composite(white, (33 * k, 278 * k))

    d.polygon([(0, 0), (84 * k, 0), (0, 81 * k)], fill=(30, 26, 72, 255))
    d.polygon([(0, 0), (79 * k, 0), (0, 76 * k)], fill=(76, 60, 160, 255))
    return image.convert("RGB").resize((128 * DENSITY, 128 * DENSITY), Image.LANCZOS)


def main():
    (ASSETS / "ui").mkdir(parents=True, exist_ok=True)
    for r in (2, 4, 6, 8, 9):
        corner(r)
    sprite("star_on", 15, 15, star(True))
    sprite("wordmark", 86, 14, wordmark)
    sprite("slashes", 27, 10, slashes)
    sprite("gear", 18, 18, gear)
    for letter in "ABXYLR":
        sprite(f"key_{letter.lower()}", 18, 18, key(letter))
    handheld().save(ASSETS / "branding/gba-trinity.png")
    shrink(handheld(), (44 * DENSITY, 25 * DENSITY)).save(ASSETS / "ui/gba.png")
    stand_in().save(ASSETS / "covers/box.png")


if __name__ == "__main__":
    main()
