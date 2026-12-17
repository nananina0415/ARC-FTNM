#!/usr/bin/env bash
# 사용법: nnix-on-pi/setup-tools.sh
#   nnix-on-pi/build.sh가 쓰는 크로스 빌드 도구를 사용자 홈에 설치한다. x86_64 리눅스에서 실행하며, 이미 있는 도구는 건너뛴다.
#   먼저 필요한 것(배포판 패키지): curl, tar, xz, gcc, cmake, make, python3, pkg-config, file
#   설치하는 것: Rust $RUST_VERSION(rustup 기본 툴체인으로 정한다), cargo-zigbuild, zig(~/tools/zig-*),
#   alsa-lib이 있는 Alpine sysroot(~/tools/alpine-$ALPINE-aarch64)
#   타이세이의 GLES 2.0 빌드에 필요한 Mesa·libdrm 개발 파일은 넣지 않는다(README.md 참고).
set -euo pipefail
RUST_VERSION=${RUST_VERSION:-1.100.1}
ZIG_VERSION=${ZIG_VERSION:-0.17.1}
ALPINE=${ALPINE:-v3.24}
TARGET=aarch64-unknown-linux-musl
TOOLS=$HOME/tools
mkdir -p "$TOOLS"
export PATH=$HOME/.cargo/bin:$PATH

for cmd in curl tar xz gcc cmake make python3 pkg-config file; do
    command -v "$cmd" >/dev/null || { echo "먼저 설치해야 합니다: $cmd" >&2; exit 1; }
done
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# Rust
if ! command -v rustup >/dev/null; then
    curl -sSf https://sh.rustup.rs -o "$TMP/rustup.sh"
    sh "$TMP/rustup.sh" -y --profile minimal --default-toolchain "$RUST_VERSION" --no-modify-path
fi
rustup toolchain install "$RUST_VERSION" --profile minimal
rustup default "$RUST_VERSION"
rustup target add --toolchain "$RUST_VERSION" "$TARGET"

# zig. build.sh는 ~/tools/zig-* 중 이름순으로 마지막 것을 쓴다
if ! ls -d "$TOOLS"/zig-* >/dev/null 2>&1; then
    curl -sSfL "https://ziglang.org/download/$ZIG_VERSION/zig-x86_64-linux-$ZIG_VERSION.tar.xz" -o "$TMP/zig.tar.xz"
    tar -xJf "$TMP/zig.tar.xz" -C "$TOOLS"
fi
command -v cargo-zigbuild >/dev/null || cargo install --locked cargo-zigbuild

# Alpine aarch64 alsa-lib sysroot
SYSROOT=$TOOLS/alpine-$ALPINE-aarch64
if [ ! -f "$SYSROOT/usr/lib/pkgconfig/alsa.pc" ]; then
    mkdir -p "$SYSROOT"
    repo=https://dl-cdn.alpinelinux.org/alpine/$ALPINE/main/aarch64
    curl -sSf "$repo/" -o "$TMP/index.html"
    for pkg in alsa-lib alsa-lib-dev; do
        apk=$(grep -o "\"$pkg-[0-9][^\"]*\.apk" "$TMP/index.html" | tr -d '"' | sort -uV | tail -1)
        curl -sSf "$repo/$apk" -o "$TMP/$pkg.apk"
        # apk는 gzip tar 여러 개를 이어 붙인 파일이다. 점으로 시작하는 패키지 정보 파일은 뺀다
        tar --ignore-zeros --warning=no-unknown-keyword --exclude='.*' -xzf "$TMP/$pkg.apk" -C "$SYSROOT"
    done
fi

echo "rust $(rustc -V | cut -d' ' -f2), zig $("$(ls -d "$TOOLS"/zig-* | tail -1)/zig" version)," \
    "alpine $ALPINE alsa $(PKG_CONFIG_LIBDIR=$SYSROOT/usr/lib/pkgconfig pkg-config --modversion alsa)"
echo "준비가 끝났습니다. nnix-on-pi/build.sh를 실행하세요."
