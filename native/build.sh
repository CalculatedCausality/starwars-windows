#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
export TMPDIR="$PWD/build" TEMP="$(wslpath -w "$PWD/build")"
export TMP="$TEMP"
cc=../toolchain/bin/i686-w64-mingw32-clang.exe
# Select only the relocation routines, leaving CD, sound and GPU calls out.
sed -n '1,4p;67p;161,263p;286,308p' src/load.c >build/relocate.inc
# Pinned MIT source ranges. Only include the interpreter operations used
# before GARDEN spawn 7 asks for navigation. Fail closed on other opcodes.
{
    sed -n '16p;168,185p' src/actor4.c
    sed -n '639,717p;797,818p;973,987p;992,995p;1017,1060p' src/actor1.c
    echo '        default: CHECK(0);'
    sed -n '1370,1389p' src/actor1.c
    sed -n '971,977p;1002,1006p;1009,1018p' src/hud.c
    sed -n '562,690p;1085,1146p' src/body.c
} >build/logic.inc
# Animation timing, key interpolation and bone composition. Keep the full
# native model pointer, and avoid deriving keys from inactive null tracks.
{
    sed -n '367,370p;387,394p;409,413p;419,469p;475,506p;512,519p' src/anim.c
    sed -n '332,361p' src/anim.c
    sed -n '294,309p;315,472p;473s/anim->keys/anim ? anim->keys : NULL/p;474,505p;506s/ADDR24(s->model)/(Model*)s->model/p;507,520p;541,545p;551,575p;581,607p;613,629p' src/game_57738.c
} >build/animation.inc
export WSLENV="TEMP:TMP:${WSLENV:-}"
flags=(-O2 -std=gnu11 -fwrapv -fno-strict-aliasing -ffunction-sections -fdata-sections -Iinclude -I. -DNON_MATCHING -DTPM_PORT)
nice -n 10 "$cc" "${flags[@]}" -c viewer.c -o build/viewer.o
nice -n 10 "$cc" build/viewer.o -o build/level.exe -lopengl32 -lgdi32 -luser32 -Wl,--gc-sections
