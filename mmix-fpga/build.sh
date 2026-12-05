#!/usr/bin/env bash
# 사용법: build.sh [보드명] [cpu|system] [--rebuild-rom] [--debug]
#   build.sh                  — 보드가 하나면 자동 선택, 대상은 cpu
#   build.sh PA100T-EDU       — 보드 지정 (앞부분 일치도 허용)
#   build.sh system           — 보드 자동 선택, 대상 system
#   build.sh PA100T-EDU system --rebuild-rom
#
# cpu   : crosscompiler로 CPU Verilog(src/cpu/)를 생성하고, Vivado로 out-of-context 합성해
#         사용량·타이밍 보고서를 저장소의 build/mmix-fpga/synth/에 낸다.
# system: crosscompiler로 보드 최상위 System Verilog(src/system/)를 생성하고, Vivado로 MIG IP 생성
#         (설정이 같으면 건너뜀)·합성·배치·배선·비트스트림을 저장소의 build/mmix-fpga/system/에 낸다.
#         부트 ROM 내용은 build/rom/<보드>/rom.bin이다. 없을 때만 nnix-os/rom/build.sh로 만들고,
#         --rebuild-rom이면 항상 다시 만든다(MMIX 툴체인 필요, nnix-os/rom/build.sh 참고).
#         --debug이면 board.tcl의 DEBUG_FEATURES(디버그 빌드 전용 보드 기능)도 켠다.
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_DIR="$REPO_DIR/build/mmix-fpga"

TARGET="cpu"
REBUILD_ROM=0
DEBUG_BUILD=0
ARGS=()
for arg in "$@"; do
    case "$arg" in
        cpu|system) TARGET="$arg" ;;
        --rebuild-rom) REBUILD_ROM=1 ;;
        --debug) DEBUG_BUILD=1 ;;
        *) ARGS+=("$arg") ;;
    esac
done
set -- "${ARGS[@]}"

# board/ 하위 디렉토리 목록 수집
BOARDS=()
for d in "$SCRIPT_DIR/board/"/*/; do
    [ -f "$d/board.tcl" ] && BOARDS+=("$(basename "$d")")
done

if [ ${#BOARDS[@]} -eq 0 ]; then
    echo "[error] board/ 에 보드가 없습니다"
    exit 1
fi

ARG1="${1:-}"

if [ -z "$ARG1" ]; then
    if [ ${#BOARDS[@]} -eq 1 ]; then
        BOARD="${BOARDS[0]}"
        echo "[build] 보드 자동 선택: $BOARD"
    else
        echo "[error] 보드명을 지정하세요. 사용 가능: ${BOARDS[*]}"
        exit 1
    fi
else
    # 정확히 일치하는 보드 먼저, 없으면 앞부분 일치
    BOARD=""
    for b in "${BOARDS[@]}"; do
        [ "$b" = "$ARG1" ] && BOARD="$b" && break
    done
    if [ -z "$BOARD" ]; then
        MATCHED=()
        for b in "${BOARDS[@]}"; do
            [[ "$b" == "$ARG1"* ]] && MATCHED+=("$b")
        done
        if [ ${#MATCHED[@]} -eq 1 ]; then
            BOARD="${MATCHED[0]}"
        elif [ ${#MATCHED[@]} -gt 1 ]; then
            echo "[error] '$ARG1' 에 일치하는 보드가 여러 개입니다: ${MATCHED[*]}"
            exit 1
        else
            echo "[error] '$ARG1' 에 일치하는 보드가 없습니다. 사용 가능: ${BOARDS[*]}"
            exit 1
        fi
    fi
fi

# Vivado 자동 탐지: PATH → /opt/Xilinx → /tools/Xilinx 순서
if command -v vivado > /dev/null 2>&1; then
    VIVADO=$(command -v vivado)
else
    VIVADO=$(find /opt/Xilinx /tools/Xilinx -path "*/bin/vivado" -type f 2>/dev/null \
             | sort -V | tail -1)
    if [ -z "$VIVADO" ]; then
        echo "[error] Vivado를 찾을 수 없습니다"
        exit 1
    fi
fi

# 보드 기능: board.tcl의 `set FEATURES {이름 ...}` 줄
FEATURE_ARGS=()
FEATURES_LINE=$(sed -n 's/^[[:space:]]*set[[:space:]]\+FEATURES[[:space:]]\+{\(.*\)}.*$/\1/p' "$SCRIPT_DIR/board/$BOARD/board.tcl")
# 디버그 빌드는 set DEBUG_FEATURES {이름 ...} 줄의 기능도 켠다
if [ $DEBUG_BUILD -eq 1 ]; then
    DEBUG_LINE=$(sed -n 's/^[[:space:]]*set[[:space:]]\+DEBUG_FEATURES[[:space:]]\+{\(.*\)}.*$/\1/p' "$SCRIPT_DIR/board/$BOARD/board.tcl")
    FEATURES_LINE="$FEATURES_LINE $DEBUG_LINE"
fi
for feature in $FEATURES_LINE; do
    FEATURE_ARGS+=(--feature "$feature")
done

# 1. 의사코드 → Verilog
echo "[build] crosscompiler ($TARGET)..."
cd "$SCRIPT_DIR"
ROM_MEM=""
if [ "$TARGET" = "system" ]; then
    echo "[build] 보드 기능: ${FEATURES_LINE:-없음}"
    python3 -m crosscompiler pseudo --top system::System --out src/system "${FEATURE_ARGS[@]}"
    REPORT_DIR="$BUILD_DIR/system/"

    # 부트 ROM: nnix-os 쪽 빌드 결과가 없거나 --rebuild-rom이면 만든다
    ROM_BIN="$REPO_DIR/build/rom/$BOARD/rom.bin"
    if [ "$REBUILD_ROM" = 1 ] || [ ! -f "$ROM_BIN" ]; then
        echo "[build] 부트 ROM ($BOARD)..."
        bash "$REPO_DIR/nnix-os/rom/build.sh" "$BOARD" "$(dirname "$ROM_BIN")"
    else
        echo "[build] 부트 ROM: 기존 $ROM_BIN 사용 (--rebuild-rom으로 다시 만든다)"
    fi
    # BootRom<8192,64>(pseudo/boot/boot.pseudo)의 초기값
    ROM_MEM="$BUILD_DIR/rom/boot_rom.mem"
    python3 "$SCRIPT_DIR/tools/bin2mem.py" "$ROM_BIN" "$ROM_MEM" 8192
else
    python3 -m crosscompiler pseudo --top cpu::Cpu --out src/cpu
    REPORT_DIR="$BUILD_DIR/synth/"
fi

# 2. Vivado
echo "[build] vivado..."
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
"$VIVADO" -mode batch \
    -log     "$BUILD_DIR/vivado.log" \
    -journal "$BUILD_DIR/vivado.jou" \
    -source  "$SCRIPT_DIR/build.tcl" \
    -tclargs "$BOARD" "$TARGET" "$ROM_MEM"

echo "[build] done. 보고서: $REPORT_DIR"
