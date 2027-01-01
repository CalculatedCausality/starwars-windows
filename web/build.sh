#!/usr/bin/env bash
# Produce the portable program only. The user's game data stays outside
# the distribution and is read on demand by the browser worker.
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="/usr/lib/llvm-14/bin:$PATH"
command -v emcc >/dev/null || { echo 'Activate Emscripten first (see README.md).' >&2; exit 1; }
out=native/build/web
mkdir -p "$out"
: >"$out/program.sha256"
bash native/gameplay.sh --web
# Map the existing SSE2 paths for spacing, targeting and poses to fixed-width Wasm SIMD.
flags=(-std=gnu11 -fwrapv -fno-strict-aliasing -ffp-contract=off -O2 -msimd128 -msse2 -DNON_MATCHING -DTPM_PORT -Inative/include -Inative -Iweb)
for name in native/viewer web/draw web/platform web/editor; do
    nice -n 10 emcc "${flags[@]}" -c "$name.c" -o "$out/${name##*/}.o"
done
# The original state machines use generic C function pointers. Preserve
# the call conventions, including callbacks with unused extra parameters.
nice -n 10 emcc -O2 "$out"/{viewer,draw,platform,editor,game}.o \
    -sENVIRONMENT=worker -sMODULARIZE -sEXPORT_NAME=createTPM -sEXIT_RUNTIME=1 \
    -sASYNCIFY=1 -sASYNCIFY_STACK_SIZE=1048576 -sEMULATE_FUNCTION_POINTER_CASTS=1 \
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 -sSTACK_SIZE=8388608 \
    -sEXPORTED_RUNTIME_METHODS=FS,callMain -sFORCE_FILESYSTEM=1 -Wl,--fatal-warnings \
    -o "$out/game.js"
sha256sum "$out"/game.{js,wasm} >"$out/program.sha256"
cat "$out/program.sha256"
