"""낙하 블록의 Windows판을 빌드하고 실행한다."""

import argparse
import shutil
import subprocess
import sys
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-only", action="store_true", help="실행 파일만 빌드")
    args = parser.parse_args()
    if sys.platform != "win32":
        parser.error("Windows에서 실행하는 스크립트입니다.")

    cmake, ninja, gcc = (shutil.which(tool) for tool in ("cmake", "ninja", "gcc"))
    if not all((cmake, ninja, gcc)):
        parser.error("CMake, Ninja, MinGW-w64 GCC를 PATH에서 찾을 수 있어야 합니다.")

    app_dir = Path(__file__).resolve().parent
    workspace = app_dir.parents[2]
    build_dir = workspace / "build" / "tetris-desktop"
    subprocess.run(
        [
            cmake, "-S", app_dir, "-B", build_dir, "-G", "Ninja",
            "-DCMAKE_BUILD_TYPE=Release",
            f"-DCMAKE_MAKE_PROGRAM={Path(ninja).as_posix()}",
            f"-DCMAKE_C_COMPILER={Path(gcc).as_posix()}",
            f"-DPython3_EXECUTABLE={Path(sys.executable).as_posix()}",
        ],
        check=True,
    )
    subprocess.run([cmake, "--build", build_dir, "--target", "tetris"], check=True)
    if args.build_only:
        return 0
    return subprocess.run([build_dir / "tetris.exe"], cwd=build_dir).returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
