#!/bin/bash
# Packs build/Trinity.elf as an installable .cia, on an Apple silicon Mac. Run it through `make cia`.
# The two packing tools are fetched once, checked and kept in build/tools: nothing is installed on this computer.
set -euo pipefail
cd "$(dirname "$0")/.."
tools=build/tools; out=build/Trinity
mkdir -p "$tools"

fetch() {  # url sha256 file
    [ -f "$3" ] || curl -sfL -m 90 -o "$3" "$1"
    echo "$2  $3" | shasum -a 256 -c - >/dev/null || { rm -f "$3"; echo "$1: arquivo diferente do esperado" >&2; exit 1; }
}
if [ ! -x "$tools/makerom-fixed" ]; then
    fetch https://github.com/3DSGuy/Project_CTR/archive/refs/tags/makerom-v0.19.0.tar.gz \
        446bd23919b7e9fa10540a784202d388a0b93ef4d7165f3990481edd2aa2f946 "$tools/makerom.tgz"
    mkdir -p "$tools/makerom-src"; tar xzf "$tools/makerom.tgz" -C "$tools/makerom-src" --strip-components 1
    # Its own version.h also defines VER_MINOR, as 19, so the middle of our version was written outside the array.
    sed -i '' 's/titleVersion\[VER_MINOR\]/titleVersion[1]/' "$tools/makerom-src/makerom/src/user_settings.c"
    make -C "$tools/makerom-src/makerom" -j4 deps >/dev/null
    make -C "$tools/makerom-src/makerom" -j4 program >/dev/null
    cp "$tools/makerom-src/makerom/bin/makerom" "$tools/makerom-fixed"
fi
if [ ! -x "$tools/bannertool" ]; then
    fetch https://github.com/carstene1ns/3ds-bannertool/archive/refs/tags/1.2.3.tar.gz \
        f3d0a83e9691bf425c0ff8a55d633df420c35b70e0309a11a877ad234b238a31 "$tools/bannertool.tgz"
    mkdir -p "$tools/src"; tar xzf "$tools/bannertool.tgz" -C "$tools/src" --strip-components 1
    # A GCC-only array in its compressor; the padding is at most 4 bytes.
    sed -i '' 's/u8 pad\[padLength\] = {0};/u8 pad[4] = {0};/' "$tools/src/source/3ds/lz11.cpp"
    cmake -S "$tools/src" -B "$tools/src/build" -DCMAKE_BUILD_TYPE=Release >/dev/null
    cmake --build "$tools/src/build" -j4 >/dev/null
    cp "$(find "$tools/src/build" -name bannertool -type f | head -1)" "$tools/bannertool"
fi

# TRINITY_BANNER=3d uses the animated model of cia/banner_model.py.
picture=(-i cia/banner.png); if [ "${TRINITY_BANNER:-}" = 3d ]; then picture=(-ci cia/banner.cgfx); fi
"$tools/bannertool" makebanner "${picture[@]}" -a cia/jingle.wav -o build/trinity.bnr
"$tools/bannertool" makesmdh -s Trinity -l "Biblioteca GBA" -p "Glauco Nascimento" -i assets/branding/icon.png \
    -r regionfree -f visible,nosavebackups -o build/trinity-cia.smdh
python3 cia/small_icon.py build/trinity-cia.smdh cia/icon-24.png
# The start-up screen is makerom's "Homebrew". TRINITY_LOGO=nosso uses cia/logo.bin: the same file with
# other pixels. Two versions of it crashed the HOME Menu, and the one there now was not tried on a console. TRINITY_LOGO=Nintendo is for one's own console only: that brand is not ours to hand out.
choice=${TRINITY_LOGO:-Homebrew}; logo=()
cp cia/trinity.rsf build/trinity.rsf
if [ "$choice" = nosso ]; then logo=(-logo cia/logo.bin)
else sed -i '' "s/^  Logo: .*/  Logo: $choice/" build/trinity.rsf; fi
version=(-major "${1:-0}" -minor "${2:-0}" -micro "${3:-0}")  # FBI shows it
for format in cxi cia; do
    "$tools/makerom-fixed" -f $format -target t -exefslogo -elf "$out.elf" -rsf build/trinity.rsf \
        ${logo[@]+"${logo[@]}"} -icon build/trinity-cia.smdh -banner build/trinity.bnr "${version[@]}" -o "$out.$format"
done
python3 -I - "$out.cia" "${1:-0}.${2:-0}.${3:-0}" <<'END'
import struct, sys
data = open(sys.argv[1], "rb").read()
header, _, _, certificates, ticket, _ = struct.unpack_from("<IHHIII", data)
title = sum((size + 63) & ~63 for size in (header, certificates, ticket))
number = struct.unpack_from(">H", data, title + 0x1DC)[0]
found = f"{number >> 10}.{number >> 4 & 63}.{number & 15}"
sys.exit(None if found == sys.argv[2] else f"version in the package: {found}, not {sys.argv[2]}")
END
