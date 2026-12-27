#!/usr/bin/env python3
"""Puts a hand-made 24 x 24 icon into an SMDH: small_icon.py file.smdh icon.png. Needs Pillow."""
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/covers"))
from make_cover import tiled_rgb565  # noqa: E402

SMDH_SIZE, SMALL_ICON = 0x36C0, 0x2040

path, icon = Path(sys.argv[1]), Image.open(sys.argv[2]).convert("RGB")
data = bytearray(path.read_bytes())
if data[:4] != b"SMDH" or len(data) != SMDH_SIZE or icon.size != (24, 24):
    sys.exit("expected an SMDH and a 24 x 24 icon")
pixels = tiled_rgb565(icon)
data[SMALL_ICON:SMALL_ICON + len(pixels)] = pixels
path.write_bytes(data)
