#!/usr/bin/env bash
# Both players use the same game rules. The platform entry points, data
# tables and rendering services are supplied by viewer.c.
set -euo pipefail
cd "$(dirname "$0")"
build=build
target=i686-w64-mingw32
extra=()
case "${1-}" in
    '') ;;
    --web)
        build=build/web
        target=wasm32-unknown-emscripten
        extra=(-Drand=tpmRand -Dsrand=tpmSrand)
        ;;
    *) echo 'Usage: bash native/gameplay.sh [--web]' >&2; exit 2 ;;
esac
mkdir -p "$build"
export TMPDIR="$PWD/$build"
modules=(actor_scripts actor_lifecycle actor_movement actor_conditions
         player_controls player_actions body_physics)
objects=()
for name in "${modules[@]}"; do
    src="clones/$name.c"
    out="$build/$name.bc"
    nice -n 10 clang-14 --target="$target" "${extra[@]}" -std=gnu11 -ffreestanding \
        -O1 -fno-inline -fno-strict-aliasing -fwrapv -DTPM_PORT -DNON_MATCHING \
        -Iinclude -I. -emit-llvm -c "$src" -o "$out"
    objects+=("$out")
done
# The library contains only gameplay code. Direct references and callback
# tables keep the required functions alive at the final link.
nice -n 10 llvm-link-14 "${objects[@]}" -o "$build/game.bc"
nice -n 10 llvm-nm-14 -u "$build/game.bc" >"$build/needs.txt"
nice -n 10 clang-14 --target="$target" -O2 -ffunction-sections -fdata-sections \
    -c "$build/game.bc" -o "$build/game.o"
