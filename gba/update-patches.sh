#!/bin/sh
# Saves what was edited in gba/build/oaf as gba/patches. Run it before build.sh, which starts again from the patches.
set -eu
cd "$(dirname "$0")/build/oaf"
# The panel is not part of the patch: build.sh copies it from gba/panel.
rm -f source/arm11/trinity_panel.c include/arm11/trinity_panel.h include/arm11/trinity_panel_font.h
git add -N include source
git diff --ignore-submodules -- include source > ../../patches/open_agb_firm.patch
cd libraries/libn3ds
git add -N include source
git diff -- include source > ../../../../patches/libn3ds.patch
