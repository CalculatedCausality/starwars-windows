#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
export TMPDIR="$PWD/build"
objects=()
sources=(src/*.c)
for src in "${sources[@]}"; do
    obj="build/$(basename "$src" .c).o"
    if nice -n 10 clang --target=i686-w64-mingw32 -std=gnu11 -ffreestanding \
        -fwrapv -fno-strict-aliasing -ffunction-sections -fdata-sections \
        -DTPM_PORT -DNON_MATCHING -Dmain=tpm_main -Iinclude -I. \
        -Werror=implicit-function-declaration -c "$src" -o "$obj"; then
        objects+=("$obj")
    fi
done
echo "${#objects[@]}/${#sources[@]} compiled"
nm -g "${objects[@]}" >build/nm.txt
awk '$1=="U"{need[$2]=1} NF==3{defined[$3]=1}
     END{for(s in need) if(!(s in defined)) {
         sub(/^_/, "", s)
         group="sdk"
         if(s ~ /^(D_|g_(Disc|File|Movie|Stream))/) group="data"
         else if(s ~ /^(memcpy|rand|sprintf|srand|strcmp|strcpy|strlen|strncmp|strncpy|toupper)$/) group="crt"
         else if(s ~ /^rt_gte_/) group="geometry"
         else if(s ~ /^(g_ram|g_rv_page|rv_waits|func_80083F00)$/) group="runtime"
         else if(s ~ /^func_/) group="sdk-address"
         print group, s
     }}' build/nm.txt \
    | LC_ALL=C sort >build/undefined.txt
test "${#objects[@]}" = "${#sources[@]}"
