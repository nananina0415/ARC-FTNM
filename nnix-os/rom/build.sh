#!/usr/bin/env bash
# 사용법: nnix-os/rom/build.sh [보드명] [출력 디렉토리]
#   BIOS ROM 이미지 rom.bin(rom.ld로 2^48에 링크한 순수 바이너리, 64KB 이하)을 만든다.
#   보드명 기본값 PA100T-EDU(drivers/<보드>/board.ld), 출력 기본값 nnix-os/build/rom/.
#
# 툴체인(mmix-knuth-mmixware-as/ld) 찾는 순서:
#   1. 환경 변수 MMIX_TOOLCHAIN: 도구 이름 앞부분까지의 접두어 (예: /opt/mmix-gcc/bin/mmix-knuth-mmixware-)
#   2. PATH의 mmix-knuth-mmixware-as
#   3. 저장소와 같은 디렉토리의 mmix-gcc/bin
set -e

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
BOARD="${1:-PA100T-EDU}"
OUT="${2:-$REPO/nnix-os/build/rom}"
TOOL=mmix-knuth-mmixware-

if [ -n "${MMIX_TOOLCHAIN:-}" ]; then
    PREFIX="$MMIX_TOOLCHAIN"
elif command -v "${TOOL}as" > /dev/null 2>&1; then
    PREFIX="$(dirname "$(command -v "${TOOL}as")")/$TOOL"
elif [ -x "$REPO/../mmix-gcc/bin/${TOOL}as" ]; then
    PREFIX="$(cd "$REPO/../mmix-gcc/bin" && pwd)/$TOOL"
else
    echo "[error] MMIX 툴체인(${TOOL}as)을 찾을 수 없습니다. MMIX_TOOLCHAIN을 지정하세요"
    exit 1
fi
if [ ! -f "$REPO/drivers/$BOARD/board.ld" ]; then
    echo "[error] drivers/$BOARD/board.ld 가 없습니다"
    exit 1
fi

mkdir -p "$OUT"
rm -f "$OUT"/*.o "$OUT/rom.bin"
for src in "$HERE"/*.s; do
    "${PREFIX}as" -I "$HERE" -o "$OUT/$(basename "${src%.s}").o" "$src"
done
# -L가 -T보다 앞이어야 rom.ld의 INCLUDE board.ld가 보드 디렉토리에서 찾아진다
"${PREFIX}ld" -L "$REPO/drivers/$BOARD" -T "$HERE/rom.ld" -o "$OUT/rom.bin" "$OUT"/*.o
echo "[rom] $OUT/rom.bin ($(wc -c < "$OUT/rom.bin") 바이트)"
