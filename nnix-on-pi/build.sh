#!/usr/bin/env bash
# 사용법: nnix-on-pi/build.sh [빌드 폴더]
#   런타임(Rust, cargo-zigbuild)을 빌드한 뒤 메뉴와 앱(CMake, zig cc)을 라즈베리 파이(aarch64 Linux, musl)용으로 빌드한다.
#   도구는 ~/scripts/vm-alpine-build.sh가 사용자 홈에 둔 것을 쓴다: rustup, zig(~/tools/zig-*), cargo-zigbuild,
#   alsa-lib이 있는 Alpine sysroot(~/tools/alpine-$ALPINE-aarch64).
#   결과: <빌드 폴더>/cmake/out/(nnix.os, 앱). 파이에서는 alsa-lib이 필요하다(musl과 함께 동적 링크).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/.." && pwd)
BUILD=${1:-$REPO/build/nnix-on-pi}
mkdir -p "$BUILD"
BUILD=$(cd "$BUILD" && pwd)
ALPINE=${ALPINE:-v3.24}
TARGET=aarch64-unknown-linux-musl
TOOLS=$HOME/tools
ZIG_DIR=$(ls -d "$TOOLS"/zig-* | tail -1)
SYSROOT=$TOOLS/alpine-$ALPINE-aarch64
export PATH=$HOME/.cargo/bin:$ZIG_DIR:$PATH

# 런타임
export PKG_CONFIG_ALLOW_CROSS=1
export PKG_CONFIG_SYSROOT_DIR=$SYSROOT
export PKG_CONFIG_LIBDIR=$SYSROOT/usr/lib/pkgconfig
export RUSTFLAGS="-C target-feature=-crt-static -L $SYSROOT/usr/lib"
export CARGO_TARGET_DIR=$BUILD/runtime
(cd "$HERE/runtime" && cargo zigbuild --release --target "$TARGET")
LIB=$BUILD/runtime/$TARGET/release/libnnix_pi.a

# zig cc를 감싼 컴파일러·아카이버(CMake는 컴파일러 인자를 하나의 실행 파일로 받는다)
mkdir -p "$BUILD/tools"
printf '#!/bin/sh\nexec "%s/zig" cc -target aarch64-linux-musl "$@"\n' "$ZIG_DIR" > "$BUILD/tools/zigcc"
printf '#!/bin/sh\nexec "%s/zig" ar "$@"\n' "$ZIG_DIR" > "$BUILD/tools/zigar"
printf '#!/bin/sh\nexec "%s/zig" ranlib "$@"\n' "$ZIG_DIR" > "$BUILD/tools/zigranlib"
chmod +x "$BUILD/tools/zigcc" "$BUILD/tools/zigar" "$BUILD/tools/zigranlib"
export NNIX_PI_TOOLS=$BUILD/tools

cmake -S "$HERE" -B "$BUILD/cmake" -DCMAKE_TOOLCHAIN_FILE="$HERE/cmake/aarch64-pi.cmake" \
    -DNNIX_PI_RUNTIME="$LIB" -DNNIX_PI_SYSROOT="$SYSROOT" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD/cmake" -j "$(nproc)"
file "$BUILD/cmake/out/"*

# cdogs는 자체 CMake 프로젝트라 따로 빌드한다(소스 apps/cdogs/cdogs-sdl-kr가 있을 때). 결과: <빌드 폴더>/cdogs/sd/cdogs.app/
CDOGS=$REPO/apps/cdogs
if [ -d "$CDOGS/cdogs-sdl-kr/src" ]; then
    python3 "$CDOGS/build_pi.py" "$BUILD/cdogs" --runtime "$LIB" --sysroot "$SYSROOT" --tools "$BUILD/tools"
    file "$BUILD/cdogs/src/cdogs.app"
fi

# 타이세이는 자체 Meson 프로젝트이며 실행 파일과 리소스를 함께 배치한다.
TAISEI=$REPO/apps/taisei
if [ -f "$TAISEI/taisei-kr/meson.build" ]; then
    python3 "$TAISEI/build_pi.py" "$BUILD/taisei" --runtime "$LIB" --sysroot "$SYSROOT" --tools "$BUILD/tools" \
        --renderer "${TAISEI_RENDERER:-nnix}"
    file "$BUILD/taisei/sd/taisei.app/taisei.app"
fi
