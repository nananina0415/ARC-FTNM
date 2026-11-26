#!/usr/bin/env bash
# 사용법: nnix-os/rom/build.sh [보드명] [출력 디렉토리]
#   BIOS ROM 이미지 rom.bin을 이 디렉토리의 CMakeLists.txt로 처음부터 다시 만든다.
#   보드명 기본값 PA100T-EDU(drivers/<보드>/board.ld), 출력 기본값 nnix-os/build/rom/.
#   툴체인 찾는 순서는 toolchain/mmix.cmake를 따른다(MMIX_TOOLCHAIN, PATH, 저장소와 같은 디렉토리의 mmix-gcc/bin).
set -e

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
BOARD="${1:-PA100T-EDU}"
OUT="${2:-$REPO/nnix-os/build/rom}"

cmake -S "$HERE" -B "$OUT" \
    -DCMAKE_TOOLCHAIN_FILE="$REPO/toolchain/mmix.cmake" \
    -DNNIX_BOARD="$BOARD"
cmake --build "$OUT" --clean-first
echo "[rom] $OUT/rom.bin ($(wc -c < "$OUT/rom.bin") 바이트)"
