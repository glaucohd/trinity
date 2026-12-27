#!/usr/bin/env python3
"""Builds assets/data/games.txt from the open libretro database (CC BY-SA 4.0): code|year|players|genre|developer.

    make_games.py FOLDER     FOLDER holds no-intro, developer, genre, releaseyear and maxusers .dat for the GBA
"""
import collections
import re
import sys
from pathlib import Path

GENRES = {  # as shown on the screen
    "Platform": "Plataforma", "Role-playing (RPG)": "RPG", "Sports": "Esportes", "Racing": "Corrida",
    "Adventure": "Aventura", "Compilation": "Coletânea", "Action": "Ação", "Strategy": "Estratégia",
    "Puzzle": "Quebra-cabeça", "Simulation": "Simulação", "Shooter": "Tiro", "Fighting": "Luta",
    "Beat'em Up": "Briga de rua", "Board": "Tabuleiro", "Card": "Cartas", "Shoot'em Up": "Tiro",
    "Casual Game": "Casual", "Pinball": "Pinball", "Music / Dancing": "Música", "Hunting and Fishing": "Caça e pesca",
    "Quiz": "Perguntas", "Various": "Variado", "Gambling": "Cassino", "Thinking": "Raciocínio",
    "Educational": "Educativo", "Sports with Animals": "Esportes",
}


def games(path):
    for block in re.split(r"^game \(", path.read_text(encoding="utf-8"), flags=re.M)[1:]:
        crc = re.search(r"\bcrc ([0-9A-Fa-f]{8})", block)
        if crc:
            yield crc[1].upper(), block


def title_of(block):
    """Title and region, without the revision: "Donkey Kong Country 3 (USA"."""
    name = re.search(r'(?:name|comment) "([^"(]+\([^),]+)', block)
    return name[1] if name else ""


def field(folder, name, pattern):
    found = {}
    for crc, block in games(folder / f"{name}.dat"):
        value = re.search(pattern, block, re.M)
        if value:
            found[crc] = value[1].strip()
    return found


def main(folder):
    fields = [field(folder, "releaseyear", r'releaseyear "?(\d{4})'), field(folder, "maxusers", r'users "?(\d+)'),
              field(folder, "genre", r'genre "([^"]+)"'), field(folder, "developer", r'developer "([^"]+)"')]
    years_by_title = collections.defaultdict(list)
    for crc, block in games(folder / "releaseyear.dat"):
        if crc in fields[0]:
            years_by_title[title_of(block)].append(fields[0][crc])
    votes = collections.defaultdict(lambda: [collections.Counter() for _ in fields])
    for crc, block in games(folder / "no-intro.dat"):
        serial = re.search(r'^\s*serial "([A-Z0-9]{4})"', block, re.M)
        if not serial:
            continue
        for counter, values in zip(votes[serial[1]], fields):
            if crc in values:
                counter[values[crc]] += 1
        if crc not in fields[0]:  # another revision for the same region may have it
            votes[serial[1]][0].update(years_by_title.get(title_of(block), []))
    lines, unknown = [], collections.Counter()
    for code, counters in sorted(votes.items()):
        # Revisions share a code. Most votes win; the earliest year does, since later ones are reprints.
        year = min(counters[0], default="")
        players, genre, developer = (min(c, key=lambda v: (-c[v], v)) if c else "" for c in counters[1:])
        if genre and genre not in GENRES:
            unknown[genre] += 1
        row = [year, players, GENRES.get(genre, ""), developer.replace("|", "/")]
        if any(row):
            lines.append("|".join([code] + row))
    for genre, count in unknown.most_common():
        print(f"genre without a name: {genre} ({count})", file=sys.stderr)
    target = Path(__file__).resolve().parents[2] / "assets/data/games.txt"
    target.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(len(lines), "games,", target.stat().st_size, "bytes")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
