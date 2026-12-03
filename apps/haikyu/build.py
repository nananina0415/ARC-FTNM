"""하이큐 배구의 NNIX용 MMIX 릴리스 앱을 빌드한다."""

import argparse
from pathlib import Path
import subprocess
import sys


APP_DIR = Path(__file__).resolve().parent
ARC_DIR = APP_DIR.parents[1]
BUILD_DIR = ARC_DIR.parent / "build" / "haikyu-mmix"
DEFAULT_TOOLCHAIN = ARC_DIR / "toolchain/mmix.cmake"
PACK_NAME = "haikyu.pak"


def add_build_arguments(parser):
    parser.add_argument("--toolchain", type=Path,
                        help="MMIX용 CMake 툴체인 파일")
    parser.add_argument("--build-dir", type=Path, default=BUILD_DIR,
                        help="빌드 출력 디렉터리")


def build(toolchain, build_dir):
    directory = build_dir.resolve()
    configure = [
        "cmake", "-S", APP_DIR, "-B", directory, "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release",
        f"-DPython3_EXECUTABLE={sys.executable}",
    ]
    cache = directory / "CMakeCache.txt"
    cached_toolchain = None
    if cache.is_file():
        cached_toolchain = next((
            line.partition("=")[2] for line in cache.read_text(encoding="utf-8").splitlines()
            if line.startswith("CMAKE_TOOLCHAIN_FILE:")
        ), None)
    if not cached_toolchain:
        configure.append(f"-DCMAKE_TOOLCHAIN_FILE={(toolchain or DEFAULT_TOOLCHAIN).resolve()}")
    elif toolchain and Path(cached_toolchain).resolve() != toolchain.resolve():
        raise SystemExit("이 빌드 디렉터리에 다른 툴체인이 설정되어 있습니다. --build-dir로 새 경로를 지정하세요.")
    subprocess.run(configure, check=True)
    subprocess.run(["cmake", "--build", directory, "--target", "haikyu_app"], check=True)
    return directory / "haikyu.app"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    add_build_arguments(parser)
    args = parser.parse_args()
    try:
        executable = build(args.toolchain, args.build_dir)
        print(executable)
        print(executable.with_name(PACK_NAME))
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except OSError as error:
        sys.exit(str(error))
