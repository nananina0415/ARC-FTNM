#!/usr/bin/env bash
# 해석기 벤치마크 .mmo 네 개(alu, mem, call, branch)를 만든다. MMIX_TOOLCHAIN은 도구 이름 앞부분까지의 접두어
# 사용법: MMIX_TOOLCHAIN=/opt/mmix-gcc/bin/mmix-knuth-mmixware- bench/build.sh [출력 폴더]
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT=${1:-$HERE}
names=(alu mem call branch)
for k in 1 2 3 4; do
    "${MMIX_TOOLCHAIN}gcc" -O2 -ffreestanding -nostdlib -DKIND=$k -o "$OUT/${names[k-1]}.mmo" "$HERE/interp.c"
done
ls -l "$OUT"/*.mmo
