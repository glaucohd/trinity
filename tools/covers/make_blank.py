#!/usr/bin/env python3
"""Makes the box of games without a picture out of a real one: its spine stays and its art goes. Needs Pillow.

  make_blank.py box.png folder

Copy the result, none.cover, to trinity/boxes/ on the card. Without it Trinity uses the box it draws itself.
The result has commercial art in it: it is for your own card and never for this repository.
"""
import argparse
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "assets"))
from draw_ui import K, blank_art, spine_edge, spine_shadow  # noqa: E402
from make_cover import tiled_rgb565  # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("picture", type=Path)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--preview", type=Path)
    args = parser.parse_args()
    image, edge = blank_art().convert("RGB"), spine_edge()
    box = Image.open(args.picture).convert("RGB").resize(image.size, Image.LANCZOS)
    spine_shadow(image, edge)
    mask = Image.new("L", image.size)
    ImageDraw.Draw(mask).polygon([(0, 0)] + [(x - K, y) for x, y in edge] + [(0, image.height)], fill=255)
    image.paste(box, mask=mask.filter(ImageFilter.GaussianBlur(K / 2)))
    image = image.resize((256, 256), Image.LANCZOS)
    if args.preview:
        image.save(args.preview)
    args.folder.mkdir(parents=True, exist_ok=True)
    (args.folder / "none.cover").write_bytes(b"LTC1" + tiled_rgb565(image))


if __name__ == "__main__":
    main()
