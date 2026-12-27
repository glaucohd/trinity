#!/usr/bin/env python3
"""Builds assets/data/boxes.txt: game code|name of its box art in the libretro-thumbnails repository, without ".png".

    make_boxes.py no-intro.dat boxarts.json

boxarts.json is the Git tree of Named_Boxarts, from api.github.com/repos/libretro-thumbnails/Nintendo_-_Game_Boy_Advance.
Only names are kept, and only of files that exist there: no picture is stored in this project.
"""
import json
import re
import sys
from pathlib import Path

REGIONS = ("USA", "World", "Europe", "Japan")
LARGEST = 1500000  # the console refuses more


def plain(name):
    """Without "(Beta)", "(Rev 1)" and the like: the lower, the better."""
    return len(re.findall(r"\(", name)), len(name), name


def main(dat, tree):
    files = {f["path"][:-4] for f in json.loads(tree.read_text())["tree"]
             if f["mode"] == "100644" and f["path"].endswith(".png") and f["size"] <= LARGEST}
    by_title = {}
    for name in files:
        by_title.setdefault(name.split(" (")[0], []).append(name)
    names = {}
    for block in re.split(r"^game \(", dat.read_text(encoding="utf-8"), flags=re.M)[1:]:
        name = re.search(r'(?:name|comment) "([^"]+)"', block)
        for serial in re.findall(r'^\s*serial "([A-Z0-9]{4})"', block, re.M):
            names.setdefault(serial, set()).add(re.sub(r'[&*/:`<>?\\|"]', "_", name[1]))
    lines, other = [], 0
    names.pop("0000", None)  # what homemade games have too
    for code, known in sorted(names.items()):
        exact = known & files
        if not exact:
            near = [n for title in {k.split(" (")[0] for k in known} for n in by_title.get(title, [])]
            for region in REGIONS:
                exact = [n for n in near if re.search(rf"\([^)]*\b{region}\b", n)]
                if exact:
                    break
            other += bool(exact)
        if exact:
            lines.append(f"{code}|{min(exact, key=plain)}")
    target = Path(__file__).resolve().parents[2] / "assets/data/boxes.txt"
    target.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(len(lines), "of", len(names), "codes,", other, "from another region,", target.stat().st_size, "bytes")


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
