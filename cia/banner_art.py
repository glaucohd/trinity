"""Pixel art of the handheld seen from behind and from its four sides, next to the front we already have.

  banner_art.py        writes cia/banner_art.png, the only texture of cia/banner_model.py. Needs Pillow.

In the 256 x 256 picture: the front at (0, 0), the back as seen from behind at (0, 90), then strips 24 pixels thick,
from the front to the back of the console: top (0, 180), bottom (0, 204), left (160, 0) and right (160, 24). The colors
of the small walls are at (160, 60): shell, plastic, coal.
"""
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
BASE, HIGH, SOFT, LINE, SHADE, DARK, INK = "#6350ae", "#8d7ed6", "#6f5dbd", "#4f3e97", "#43347f", "#31255f", "#241a52"
WHITE, PLASTIC, DULL, RIM = "#fbfaf8", "#deddda", "#b4b3ba", "#6a6975"
COAL, SOOT, STEEL = "#2a2d2d", "#151717", "#6b6d69"

front = Image.open(ROOT / "assets/branding/gba-trinity.png").convert("RGBA")
W, H = front.size
solid = {(x, y) for x in range(W) for y in range(H) if front.getpixel((x, y))[3] > 230}
grey = lambda c: max(c[:3]) - min(c[:3]) < 14
plastic = {p for p in solid if grey(front.getpixel(p)) and (p[0] < 6 or p[0] > W - 7 or (p[1] < 17 and not 34 < p[0] < W - 35))}

# The back keeps the outline, the shoulder buttons and the rails: the shape is the same from both sides.
back = front.copy()
for x, y in solid - plastic:
    if all((x + dx, y + dy) in solid - plastic for dx in range(-3, 4) for dy in range(-3, 4)):
        back.putpixel((x, y), (0x63, 0x50, 0xAE, 255))
d = ImageDraw.Draw(back)


def box(x0, y0, x1, y1, fill, edge=None, corner=True):
    d.rectangle((x0, y0, x1, y1), fill=fill, outline=edge)
    if corner:  # one pixel off each corner
        for x in (x0, x1):
            for y in (y0, y1):
                d.point((x, y), fill=BASE)


# The hollows of the grips, darker toward the battery box.
for y in range(44, 82):
    reach = 2 + (y - 44) // 4
    d.line((43 - reach, y, 43, y), fill=LINE)
    d.line((112, y, 112 + reach, y), fill=LINE)
    d.line((43 - reach // 2, y, 43, y), fill=SHADE)
    d.line((112, y, 112 + reach // 2, y), fill=SHADE)
d.line((37, 7, 118, 7), fill=SOFT)

box(50, 9, 105, 24, PLASTIC, DULL)  # serial number, with bars that mean nothing
for x, bar in enumerate("1101001011010011010110010110100110101101001011011"):
    if bar == "1":
        d.line((53 + x, 11, 53 + x, 18), fill=COAL)
for x, mark in enumerate("1011011101011011101101"):
    if mark == "1":
        d.line((67 + x, 20, 67 + x, 22), fill=COAL)

d.polygon([(39, 26), (116, 26), (113, 41), (42, 41)], fill=COAL, outline=SOOT)  # the plate
FONT = {"T": ("111", "010", "010", "010", "010"), "R": ("110", "101", "110", "101", "101"), "I": ("1", "1", "1", "1", "1"),
        "N": ("1001", "1101", "1011", "1001", "1001"), "Y": ("101", "101", "010", "010", "010")}


def write(text, x, y, color):
    for letter in text:
        for row, bits in enumerate(FONT[letter]):
            for column, bit in enumerate(bits):
                if bit == "1":
                    d.point((x + column, y + row), fill=color)
        x += len(FONT[letter][0]) + 1


write("TRINITY", 44, 28, PLASTIC)
for x0, x1, y in ((76, 86, 30), (89, 108, 30), (44, 110, 34), (45, 103, 36), (46, 56, 39), (99, 108, 39)):
    for x in range(x0, x1 + 1):
        if (x * 7 + y) % 5:
            d.point((x, y), fill=STEEL)

d.rectangle((44, 43, 111, 83), fill=BASE, outline=DARK)  # battery door
d.line((45, 44, 110, 44), fill=HIGH)
d.line((45, 45, 45, 82), fill=SOFT)
for x in (48, 107):
    d.line((x, 47, x, 78), fill=LINE)
d.rectangle((70, 38, 85, 49), fill=SHADE, outline=INK)  # its latch
d.rectangle((73, 45, 82, 47), fill=BASE, outline=HIGH)
box(59, 58, 97, 70, COAL, SOOT)
for x0, x1, y in ((66, 94, 60), (63, 93, 62), (69, 87, 64), (62, 94, 67)):
    for x in range(x0, x1 + 1):
        if (x * 3 + y) % 7 and (x + y) % 4:
            d.point((x, y), fill=DULL)
d.polygon([(63, 59), (61, 62), (65, 62)], fill="#e8c14a")

SCREWS = ((39, 6), (116, 6), (28, 19), (127, 19), (10, 66), (145, 66))
for x, y in SCREWS:
    d.ellipse((x - 3, y - 3, x + 3, y + 3), fill=DARK)
    d.ellipse((x - 2, y - 2, x + 2, y + 2), fill=RIM)
    d.line((x - 1, y, x + 1, y), fill=SOOT)
    d.line((x, y - 1, x, y + 1), fill=SOOT)
    d.point((x - 1, y - 1), fill=DULL)
d.rectangle((147, 57, 150, 61), fill=INK)  # where the strap goes
d.line((148, 57, 148, 61), fill=SHADE)
for x in range(W):  # nothing may leave the outline
    for y in range(H):
        if (x, y) not in solid:
            back.putpixel((x, y), (0, 0, 0, 0))

sheet = Image.new("RGB", (256, 256), BASE)
sheet.paste(front, (0, 0), front)
sheet.paste(back, (0, 90), back)

THICK = 24
SHELL = (SOFT,) * 4 + (BASE,) * 7 + (SHADE, INK, HIGH) + (BASE,) * 6 + (LINE,) * 4  # two halves and their seam
CLEAR = (RIM,) * 5 + (DULL, WHITE, WHITE) + (PLASTIC,) * 6 + (DULL, DULL) + (RIM,) * 8


def strip(left, row, length, first):
    for i in range(length):
        colors = CLEAR if first(i) in plastic else SHELL
        for depth in range(THICK):
            sheet.paste(colors[depth], (left + i, row + depth, left + i + 1, row + depth + 1))


column = lambda x: [y for y in range(H) if (x, y) in solid]
across = lambda y: [x for x in range(W) if (x, y) in solid]
strip(0, 180, W, lambda x: (x, min(column(x))) if column(x) else (0, 0))
strip(0, 204, W, lambda x: (x, max(column(x))) if column(x) else (0, 0))
strip(160, 0, H, lambda y: (min(across(y)), y) if across(y) else (0, 0))
strip(160, 24, H, lambda y: (max(across(y)), y) if across(y) else (0, 0))
s = ImageDraw.Draw(sheet)
s.rectangle((44, 195, 111, 201), fill=SOOT, outline=INK)  # top: the mouth of the cartridge slot
s.line((46, 201, 109, 201), fill=HIGH)
s.rectangle((69, 185, 86, 189), fill=COAL, outline=INK)  # and the link port
s.line((72, 187, 83, 187), fill=DULL)
s.rectangle((40, 209, 51, 213), fill=DARK, outline=INK)  # bottom: power switch
s.rectangle((41, 210, 45, 212), fill=PLASTIC)
s.ellipse((104, 208, 111, 215), fill=SOOT, outline=RIM)  # headphones
s.rectangle((117, 209, 127, 213), fill=COAL, outline=INK)  # volume wheel
for x in range(118, 127, 2):
    s.line((x, 210, x, 212), fill=STEEL)
for i, color in enumerate((SHADE, DULL, SOOT)):
    s.rectangle((160 + i * 4, 60, 163 + i * 4, 63), fill=color)
sheet.save(ROOT / "cia/banner_art.png")
back.save(ROOT / "assets/branding/gba-trinity-back.png")
