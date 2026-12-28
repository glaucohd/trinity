# Third-party components

The app is statically linked with these devkitPro libraries, in the versions of the image pinned in the `Makefile`:

| Component | Version | License |
|---|---|---|
| libctru | 2.7.0 | zlib |
| citro3d | 1.7.1 | zlib |
| citro2d | 1.7.0 | zlib |
| curl | 8.4.0 | curl (MIT style) |
| mbedTLS | 2.28.8 | Apache-2.0 |
| libpng | 1.6.53 | libpng-2.0 |
| zlib | 1.3.1 | zlib |

It also includes newlib and the GCC runtime, under the licenses distributed with devkitARM.

## GBA engine

[open_agb_firm](https://github.com/profi200/open_agb_firm) and [libn3ds](https://github.com/profi200/libn3ds), GPL-3.0, with
the patches in `gba/patches/`. They have their own notices.

## Fonts

- **Figtree**, Copyright 2022 The Figtree Project Authors, commit `032dfa7f`. SIL Open Font License 1.1: `assets/fonts/OFL.txt`.
- **Oxanium**, by The Oxanium Project Authors, https://github.com/sevmeyer/oxanium, for the TRINITY lettering
  (`assets/fonts/Oxanium.ttf`). SIL Open Font License 1.1: `assets/fonts/OFL-Oxanium.txt`.

## Game data

`assets/data/games.txt` (year, players, genre and developer) was built by `tools/metadata/make_games.py` from
libretro-database, https://github.com/libretro/libretro-database, commit `75b018f6`. License: CC BY-SA 4.0,
https://creativecommons.org/licenses/by-sa/4.0/. Changes: GBA only, grouped by game code, genres in Portuguese.

## Covers

`assets/data/boxes.txt` only has file names from libretro-thumbnails, matched to game codes by
`tools/metadata/make_boxes.py` with the No-Intro data in libretro-database (CC BY-SA 4.0). The images are not here: the
console downloads each one to its own SD card. They belong to the owners of the games.

`assets/data/roots.pem` has certificate authorities from Mozilla's list (MPL-2.0).

## Packaging tools

- **makerom** (3DSGuy, MIT), https://github.com/3DSGuy/Project_CTR. The "Homebrew" start-up logo of the package comes from it.
  `cia/logo.bin`, off by default, starts from the "homebrew" logo of makerom v0.19.0: its structure and timing, with our own
  art (`cia/make_logo.py`).
- **pycgfx** (skyfloogle, MIT), https://github.com/skyfloogle/pycgfx. It converted `cia/banner_model.py` into
  `cia/banner.cgfx`. The program itself is not in the package.

## Art and trademarks

The pixel art console comes from the author's visual kit, and the name under its screen was redrawn here. The icon is our own
(`tools/assets/make_icon.py`). "Game Boy Advance" is a trademark of Nintendo, used only to identify the platform.
