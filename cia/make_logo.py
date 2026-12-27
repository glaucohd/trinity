#!/usr/bin/env python3
"""Makes cia/logo.bin, what the console shows while Trinity starts. Needs Pillow.

  make_logo.py ncch_logo.h cia/logo.bin [preview.png]

ncch_logo.h is makerom's (v0.19.0, MIT). Only the pixels of its "homebrew" logo change: our name instead of the word, our
diagonal lines instead of the squares, black instead of the waves. Layout, animations, sizes and formats stay as they
are, because a version that rewrote them crashed the HOME Menu of an Old 3DS (27/12/2026).
"""
import re
import struct
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
SIZE = 0x2000
LEVELS = [(2, 8), (5, 17), (9, 29), (13, 42), (18, 60), (24, 80), (33, 106), (47, 183)]


def unpack(data):
    assert data[0] == 0x11
    size, out, i = int.from_bytes(data[1:4], "little"), bytearray(), 4
    while len(out) < size:
        flags = data[i]
        i += 1
        for bit in range(7, -1, -1):
            if len(out) >= size:
                break
            if not flags >> bit & 1:
                out.append(data[i])
                i += 1
                continue
            kind = data[i] >> 4
            if kind == 0:
                length, i = ((data[i] & 15) << 4 | data[i + 1] >> 4) + 0x11, i + 1
            elif kind == 1:
                length, i = ((data[i] & 15) << 12 | data[i + 1] << 4 | data[i + 2] >> 4) + 0x111, i + 2
            else:
                length = kind + 1
            back = ((data[i] & 15) << 8 | data[i + 1]) + 1
            i += 2
            for _ in range(length):
                out.append(out[-back])
    return bytes(out)


def pack(data):
    out, seen, i = bytearray([0x11]) + len(data).to_bytes(3, "little"), {}, 0

    def remember(at):
        seen.setdefault(data[at:at + 3], []).append(at)

    while i < len(data):
        flags, body = 0, bytearray()
        for bit in range(7, -1, -1):
            if i >= len(data):
                break
            best, back = 0, 0
            for at in reversed(seen.get(data[i:i + 3], [])[-256:]):
                if i - at > 0x1000:
                    break
                if i - at < 2:  # none of the start-up screens in makerom has it, and one that did crashed the HOME Menu
                    continue
                length, limit = 3, min(len(data) - i, 0x600)
                while length < limit and data[at + length] == data[i + length]:
                    length += 1
                if length > best:
                    best, back = length, i - at - 1
                if best == limit:
                    break
            if best < 3:
                body.append(data[i])
                remember(i)
                i += 1
                continue
            flags |= 1 << bit
            if best <= 0x10:
                body += bytes([(best - 1) << 4 | back >> 8, back & 255])
            elif best <= 0x110:
                n = best - 0x11
                body += bytes([n >> 4, (n & 15) << 4 | back >> 8, back & 255])
            else:
                n = best - 0x111
                body += bytes([0x10 | n >> 12, n >> 4 & 255, (n & 15) << 4 | back >> 8, back & 255])
            for at in range(i, i + best):
                remember(at)
            i += best
        out += bytes([flags]) + body
    return bytes(out)


def half(pixels):
    """The closest color and levels for 8 pixels: error, color, table, index of each pixel."""
    mean, best = [sum(p[c] for p in pixels) / 8 for c in range(3)], None
    for shift in range(-68, 69, 17):
        color = [max(0, min(15, round((m + shift) / 17))) for m in mean]
        for table, (small, large) in enumerate(LEVELS):
            error, picks = 0, []
            for p in pixels:
                options = [(sum((p[c] - max(0, min(255, color[c] * 17 + step))) ** 2 for c in range(3)), n)
                           for n, step in enumerate((small, large, -small, -large))]
                least = min(options)
                error += least[0]
                picks.append(least[1])
            if best is None or error < best[0]:
                best = (error, color, table, picks)
    return best


def etc1(block, cache={}):
    """block[y][x], 4 x 4 colors, as the console stores it."""
    key = tuple(map(tuple, block))
    if key in cache:
        return cache[key]
    best = None
    for flip in (0, 1):
        spots = [[(x, y) for x in range(4) for y in range(4) if (y > 1 if flip else x > 1) == side] for side in (False, True)]
        sides = [half([block[y][x] for x, y in side]) for side in spots]
        if best is None or sides[0][0] + sides[1][0] < best[0]:
            low = 0
            for side, found in zip(spots, sides):
                for (x, y), n in zip(side, found[3]):
                    low |= (n & 1) << (x * 4 + y) | (n >> 1) << (x * 4 + y + 16)
            a, b = sides
            high = sum((a[1][c] << 4 | b[1][c]) << (24 - 8 * c) for c in range(3)) | a[2] << 5 | b[2] << 2 | flip
            best = (a[0] + b[0], struct.pack("<Q", high << 32 | low))
    cache[key] = best[1]
    return best[1]


def texture(image):
    out, at = bytearray(), image.load()
    for ty in range(0, image.height, 8):
        for tx in range(0, image.width, 8):
            for by, bx in ((0, 0), (0, 4), (4, 0), (4, 4)):
                out += etc1([[at[tx + bx + x, ty + by + y] for x in range(4)] for y in range(4)])
    return bytes(out)


def picture(raw, width, height):
    image, at = Image.new("RGB", (width, height)), 0
    for ty in range(0, height, 8):
        for tx in range(0, width, 8):
            for by, bx in ((0, 0), (0, 4), (4, 0), (4, 4)):
                value = struct.unpack_from("<Q", raw, at)[0]
                at += 8
                high, low = value >> 32, value & 0xFFFFFFFF
                colors = []
                for shift in (24, 16, 8):
                    if high & 2:
                        first, step = high >> (shift + 3) & 31, high >> shift & 7
                        second = first + step - (8 if step > 3 else 0)
                        colors.append((first << 3 | first >> 2, second << 3 | second >> 2))
                    else:
                        colors.append(((high >> (shift + 4) & 15) * 17, (high >> shift & 15) * 17))
                for x in range(4):
                    for y in range(4):
                        side = y > 1 if high & 1 else x > 1
                        step = LEVELS[high >> (2 if side else 5) & 7][low >> (x * 4 + y) & 1]
                        step = -step if low >> (x * 4 + y + 16) & 1 else step
                        image.putpixel((tx + bx + x, ty + by + y), tuple(max(0, min(255, c[side] + step)) for c in colors))
    return image


def files(data):
    table = struct.unpack_from("<I", data, 16)[0]
    count = struct.unpack_from("<I", data, table + 8)[0]
    found = {}
    for i in range(count):
        name, offset, length = struct.unpack_from("<III", data, table + i * 12)
        if name >> 24:
            continue
        at = end = table + count * 12 + name
        while data[end:end + 2] != b"\0\0":
            end += 2
        found[data[at:end].decode("utf-16le")] = (table + i * 12 + 4, offset, length)
    return found


def word():
    """256 x 64; the console shows the first 225 x 40."""
    k = 4
    font = ImageFont.truetype(str(ROOT / "assets/fonts/Oxanium.ttf"), 38 * k)
    font.set_variation_by_axes([700])
    gap, widths = 6 * k, [font.getlength(c) for c in "TRINITY"]
    image = Image.new("L", (225 * k, 40 * k))
    x, draw = (image.width - sum(widths) - gap * 6) / 2, ImageDraw.Draw(image)
    assert x >= 0
    for letter, width in zip("TRINITY", widths):
        draw.text((x, image.height / 2), letter, 255, font, "lm")
        x += width + gap
    full = Image.new("L", (256, 64))
    full.paste(image.resize((225, 40), Image.LANCZOS), (0, 0))
    return full.convert("RGB")


def lines():
    """256 x 256, drifting and repeated by the original animation, so nothing touches the edges."""
    k = 4
    image = Image.new("RGB", (256 * k, 256 * k))
    draw = ImageDraw.Draw(image)
    for left, top, count, color in ((18, 22, 3, (74, 78, 128)), (150, 60, 2, (50, 53, 92)), (62, 122, 2, (50, 53, 92)),
                                    (172, 170, 3, (74, 78, 128)), (28, 208, 1, (50, 53, 92))):
        for n in range(count):
            x = left + n * 18
            draw.polygon([(a * k, b * k) for a, b in ((x, top + 28), (x + 16, top), (x + 25, top), (x + 9, top + 28))], fill=color)
    return image.resize((256, 256), Image.LANCZOS)


header = Path(sys.argv[1]).read_text()
packed = bytes(int(n, 16) for n in re.findall(r"0x([0-9A-Fa-f]{1,2})\b", re.search(r"\bHomebrew_LZ\[0x2000\]\s*=\s*\{(.*?)\}", header, re.S)[1]))
original = unpack(packed)
data, found, pixels = bytearray(original), files(original), set()
for name, image in (("logo.bclim", word()), ("bubbles.bclim", lines()), ("waves.bclim", Image.new("RGB", (256, 64)))):
    _, offset, length = found[name]
    raw = texture(image)
    assert len(raw) == length - 40, name  # the 40 bytes after the pixels describe them
    data[offset:offset + len(raw)] = raw
    pixels.update(range(offset, offset + len(raw)))
assert len(data) == len(original)
assert all(data[i] == original[i] for i in range(len(data)) if i not in pixels)

result = pack(bytes(data))
assert unpack(result) == bytes(data) and len(result) <= SIZE, len(result)
Path(sys.argv[2]).write_bytes(result.ljust(SIZE, b"\0"))
print("logo:", len(result), "of", SIZE, "bytes; only pixels changed")

if len(sys.argv) > 3:  # roughly the top screen at rest; the console decides the exact blending
    parts = {n: picture(data[found[n][1]:], *size) for n, size in (("logo.bclim", (256, 64)), ("bubbles.bclim", (256, 256)))}
    screen = Image.new("RGB", (400, 240))
    for x in range(-56, 400, 256):
        screen.paste(parts["bubbles.bclim"], (x, -8))
    name = parts["logo.bclim"].crop((0, 0, 225, 40)).resize((205, 37), Image.LANCZOS)
    screen.paste((255, 255, 255), (98, 102), name.convert("L"))
    screen.resize((1200, 720), 0).save(sys.argv[3])
