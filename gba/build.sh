#!/bin/sh
# Builds the GBA engine: open_agb_firm at a fixed commit plus our patches, packed so that Luma accepts it as agb.firm.
# Output: gba/build/agb_o3ds.firm and gba/build/agb_n3ds.firm. Nothing here writes to an SD card.
set -eu
cd "$(dirname "$0")"
OAF=401c3dff900f658d3edf77ababcfaf5dca54a0a8
LIBN3DS=ccbb6a94d60bea2e6a1901263251636b192bad3f
python3 panel/make_font.py --check
IMAGE=$(awk '/^IMAGE/{print $3}' ../Makefile)
mkdir -p build
if [ ! -d build/oaf ]; then
    git clone -q https://github.com/profi200/open_agb_firm build/oaf
    git -C build/oaf checkout -q $OAF
    git -C build/oaf submodule update -q --init --recursive libraries
fi
# Without its own .git, git would act on the repository around it.
if [ ! -e build/oaf/.git ] || [ ! -e build/oaf/libraries/libn3ds/.git ] ||
   [ "$(git -C build/oaf rev-parse HEAD)" != $OAF ] || [ "$(git -C build/oaf/libraries/libn3ds rev-parse HEAD)" != $LIBN3DS ]; then
    echo "gba/build/oaf is not the expected open_agb_firm" >&2
    exit 1
fi
rm -f build/oaf/include/arm11/eeprom_type.h
git -C build/oaf reset -q
git -C build/oaf checkout -q -- source include
git -C build/oaf apply ../../patches/open_agb_firm.patch
cp panel/trinity_panel.c build/oaf/source/arm11/
cp panel/trinity_panel.h panel/trinity_panel_font.h build/oaf/include/arm11/
rm -f build/oaf/libraries/libn3ds/include/arm9/save_file.h
git -C build/oaf/libraries/libn3ds reset -q
git -C build/oaf/libraries/libn3ds checkout -q -- source include
git -C build/oaf/libraries/libn3ds apply ../../../../patches/libn3ds.patch

cc -std=c17 -g -Wall -Wextra -Werror -fsanitize=address,undefined -Ibuild/oaf/libraries/libn3ds/include/arm9 \
    tests/save_file_test.c -o build/save_file_test
build/save_file_test
cc -std=c17 -g -Wall -Wextra -Werror -fsanitize=address,undefined -Ibuild/oaf/include \
    tests/eeprom_type_test.c -o build/eeprom_type_test
build/eeprom_type_test
cc -std=c17 -g -Wall -Wextra -Werror -fsanitize=address,undefined -Ibuild/oaf/include \
    panel/trinity_panel.c tests/panel_test.c -o build/panel_test
build/panel_test

docker run --rm -v "$PWD/build/oaf":/work -w /work "$IMAGE" sh -c '
    make clean >/dev/null 2>&1; rm -f arm9/*.bin arm11/*.bin
    make -j4 NO_DEBUG=1 VERS_STRING=trinity-0.1 VERS_MAJOR=0 VERS_MINOR=1 \
        arm9/open_agb_firm9.bin arm11/open_agb_firm11.bin' > build/engine.log 2>&1 || { tail -30 build/engine.log; exit 1; }
if grep -E 'warning: .*\[-W' build/engine.log; then exit 1; fi

BINARIES="--arm9 build/oaf/arm9/open_agb_firm9.bin --arm11 build/oaf/arm11/open_agb_firm11.bin"
python3 wrapper/build_agb_wrapper.py $BINARIES --output-dir build
python3 wrapper/validate_agb_wrapper.py $BINARIES build/agb_o3ds.firm build/agb_n3ds.firm
(cd wrapper && python3 -m unittest discover -q -s tests)
