#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
if (($#)); then
    echo 'Usage: bash native/build.sh' >&2
    exit 2
fi
mkdir -p build
# Invalidate the previous receipt even if compilation fails before linking.
: >build/level.exe.sha256
export TMPDIR="$PWD/build" TEMP="$(wslpath -w "$PWD/build")"
export TMP="$TEMP"
cc=../toolchain/bin/i686-w64-mingw32-clang.exe
bash recovered.sh
export WSLENV="TEMP:TMP:${WSLENV:-}"
flags=(-O2 -std=gnu11 -fwrapv -fno-strict-aliasing -ffunction-sections -fdata-sections -Iinclude -I. -DNON_MATCHING -DTPM_PORT)
nice -n 10 "$cc" "${flags[@]}" -c viewer.c -o build/viewer.o
nice -n 10 "$cc" "${flags[@]}" -c editor/main.c -o build/editor.o
nice -n 10 "$cc" build/viewer.o build/editor.o build/game.o -o build/level.exe -lopengl32 -lgdi32 -luser32 -lwinmm -Wl,--gc-sections,-Map,build/level.map
sha256sum build/level.exe >build/level.exe.sha256
