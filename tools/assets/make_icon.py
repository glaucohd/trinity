#!/usr/bin/env python3
"""Draws the app's icon, a T in three pieces: assets/branding/icon.png (48 x 48) and cia/icon-24.png. Needs Pillow."""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent.parent
K = 16
SIDE = 48 * K
TOP, BOTTOM = (98, 84, 210), (44, 38, 122)
PIECES = [([(8, 10), (40, 10), (37.5, 18.5), (5.5, 18.5)], (255, 255, 255)),
          ([(19.6, 21.5), (28.2, 21.5), (23.4, 39), (14.8, 39)], (185, 194, 255)),
          ([(31, 21.5), (36.6, 21.5), (34.2, 30), (28.6, 30)], (133, 146, 240))]

column = Image.new("RGB", (1, 48))
for y in range(48):
    column.putpixel((0, y), tuple(round(a + (b - a) * y / 47) for a, b in zip(TOP, BOTTOM)))
icon = column.resize((SIDE, SIDE), Image.BICUBIC)
for points, color in PIECES:
    shape = Image.new("L", (SIDE, SIDE))
    ImageDraw.Draw(shape).polygon([(x * K, y * K) for x, y in points], fill=255)
    shape = shape.filter(ImageFilter.GaussianBlur(0.6 * K)).point(lambda v: 255 if v > 127 else 0)  # round corners
    shadow = Image.new("L", (SIDE, SIDE))
    shadow.paste(shape, (0, int(1.5 * K)))
    icon.paste((10, 10, 35), (0, 0), shadow.filter(ImageFilter.GaussianBlur(1.2 * K)).point(lambda v: v * 45 // 100))
    icon.paste(color, (0, 0), shape)
icon.resize((48, 48), Image.LANCZOS).save(ROOT / "assets/branding/icon.png")
icon.resize((24, 24), Image.LANCZOS).save(ROOT / "cia/icon-24.png")
