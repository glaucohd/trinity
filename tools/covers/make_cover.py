#!/usr/bin/env python3
"""Turns the front of a game's box into the picture Trinity shows. Needs Pillow. Downloads nothing.

  make_cover.py picture.png game.gba folder
  make_cover.py picture.png AGB-BZME folder

The code comes from the game, which is only read. Copy the result to trinity/boxes/ on the card.
"""
import argparse
import struct
from pathlib import Path

from PIL import Image


def tiled_rgb565(image):
    pixels, out = image.load(), bytearray()
    for ty in range(0, image.height, 8):
        for tx in range(0, image.width, 8):
            for i in range(64):
                x = (i & 1) | (i >> 1 & 2) | (i >> 2 & 4)
                y = (i >> 1 & 1) | (i >> 2 & 2) | (i >> 3 & 4)
                r, g, b = pixels[tx + x, ty + y]
                out += struct.pack("<H", r >> 3 << 11 | g >> 2 << 5 | b >> 3)
    return bytes(out)


def code_of(game):
    """AGB-xxxx, given as it is or read from the header of the ROM."""
    if Path(game).suffix.lower() != ".gba":
        return game.upper()
    with open(game, "rb") as rom:
        rom.seek(0xAC)
        return "AGB-" + rom.read(4).decode("ascii", "replace")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("picture", type=Path)
    parser.add_argument("game", help="the .gba file, or a code such as AGB-BZME")
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    code = code_of(args.game)
    maker, _, game = code.partition("-")
    if maker != "AGB" or len(game) != 4 or not (game.isascii() and game.isalnum()):
        parser.error(f"no usable game code: {code!r}. It looks like AGB-BZME")

    picture = Image.open(args.picture).convert("RGB")
    # GBA boxes are square: a small difference is only a loose crop, a large one is another kind of picture.
    if not 0.85 <= picture.width / picture.height <= 1.18:
        parser.error("that picture is not square enough for the front of a GBA box")
    args.folder.mkdir(parents=True, exist_ok=True)
    target = args.folder / f"{code}.cover"
    target.write_bytes(b"LTC1" + tiled_rgb565(picture.resize((256, 256), Image.LANCZOS)))
    print(target)


if __name__ == "__main__":
    main()
