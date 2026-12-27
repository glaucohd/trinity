#!/usr/bin/env python3
"""Draws docs/images/brasil.png, the flag at the top of the README: 40 x 28 pixels, enlarged without smoothing."""
from PIL import Image

W, H, SCALE = 40, 28, 5  # 10 by 7, the proportion of the real one
GREEN, YELLOW, BLUE, WHITE = "#009440", "#FFCB00", "#302681", "#FFFFFF"
DARK = {GREEN: "#007A35", YELLOW: "#E0AE00", BLUE: "#251D66", WHITE: "#D5DAEA"}
STARS = {(15, 17), (18, 17), (17, 19), (20, 19), (22, 18), (21, 20)}


def color(x, y):
    dx, dy = x - (W - 1) / 2, y - (H - 1) / 2
    if dx * dx + dy * dy <= 7.2 ** 2:
        top = 12 if x < 16 else 11 if x < 19 else 12 if x < 22 else 13 if x < 25 else 15  # the arc of the motto
        if top <= y <= top + 1:
            return WHITE
        return WHITE if (x, y) in STARS else BLUE
    return YELLOW if abs(dx) / 17.2 + abs(dy) / 11.6 <= 1 else GREEN


def wave(x):  # one pixel up or down, and which folds are in the shade
    return (0, 1, 1, 0, 0, -1, -1, 0)[x * 8 // W], x * 8 // W in (2, 3, 7)


flag = Image.new("RGBA", (W, H + 2))
for x in range(W):
    lift, shaded = wave(x)
    for y in range(H):
        c = color(x, y)
        c = DARK[c] if shaded else c
        flag.putpixel((x, y + 1 + lift), tuple(int(c[i:i + 2], 16) for i in (1, 3, 5)) + (255,))
flag.resize((W * SCALE, (H + 2) * SCALE), Image.NEAREST).save("docs/images/brasil.png")
