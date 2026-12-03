"""하이큐 배구의 MMIX 또는 Windows 릴리스 앱을 빌드한다."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys


APP_DIR = Path(__file__).resolve().parent
ARC_DIR = APP_DIR.parents[1]
BUILD_ROOT = ARC_DIR.parent / "build"
BUILD_DIRS = {"mmix": BUILD_ROOT / "haikyu-mmix", "windows": BUILD_ROOT / "haikyu-desktop"}
DEFAULT_TOOLCHAIN = ARC_DIR / "toolchain/mmix.cmake"
PACK_NAME = "haikyu.pak"


def add_build_arguments(parser):
    parser.add_argument("--target", choices=BUILD_DIRS, help="빌드 대상 플랫폼")
    parser.add_argument("--toolchain", type=Path,
                        help="MMIX용 CMake 툴체인 파일")
    parser.add_argument("--build-dir", type=Path,
                        help="빌드 출력 디렉터리")


def build(toolchain, build_dir, *, target="mmix"):
    directory = (build_dir or BUILD_DIRS[target]).resolve()
    windows = target == "windows"
    configure = [
        "cmake", "-S", APP_DIR, "-B", directory, "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release",
        f"-DPython3_EXECUTABLE={sys.executable}",
        f"-DHAIKYU_WINDOWS={'ON' if windows else 'OFF'}",
    ]
    cache = directory / "CMakeCache.txt"
    cached_toolchain = None
    if cache.is_file():
        lines = cache.read_text(encoding="utf-8").splitlines()
        cached_toolchain = next((
            line.partition("=")[2] for line in lines
            if line.startswith("CMAKE_TOOLCHAIN_FILE:")
        ), None)
        if (windows and cached_toolchain) or (not windows and "HAIKYU_WINDOWS:BOOL=ON" in lines):
            raise SystemExit("이 빌드 디렉터리에 다른 대상이 설정되어 있습니다. --build-dir로 새 경로를 지정하세요.")
    if windows:
        if toolchain:
            raise SystemExit("--toolchain은 MMIX 빌드에 사용하세요.")
        if not cache.is_file():
            gcc = shutil.which("gcc")
            if not gcc:
                raise SystemExit("Windows 빌드에는 PATH에 MinGW-w64 GCC가 필요합니다.")
            configure.append(f"-DCMAKE_C_COMPILER={Path(gcc).as_posix()}")
    elif not cached_toolchain:
        configure.append(f"-DCMAKE_TOOLCHAIN_FILE={(toolchain or DEFAULT_TOOLCHAIN).resolve()}")
    elif toolchain and Path(cached_toolchain).resolve() != toolchain.resolve():
        raise SystemExit("이 빌드 디렉터리에 다른 툴체인이 설정되어 있습니다. --build-dir로 새 경로를 지정하세요.")
    subprocess.run(configure, check=True)
    environment = os.environ.copy()
    local_deps = BUILD_ROOT / "haikyu-deps"
    if local_deps.is_dir():
        python_paths = [str(local_deps)]
        if environment.get("PYTHONPATH"):
            python_paths.append(environment["PYTHONPATH"])
        environment["PYTHONPATH"] = os.pathsep.join(python_paths)
    subprocess.run(["cmake", "--build", directory, "--target", "haikyu_app"], check=True, env=environment)
    return directory / ("haikyu.exe" if windows else "haikyu.app")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    add_build_arguments(parser)
    args = parser.parse_args()
    try:
        executable = build(args.toolchain, args.build_dir, target=args.target or "mmix")
        print(executable)
        print(executable.with_name(PACK_NAME))
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except OSError as error:
        sys.exit(str(error))
