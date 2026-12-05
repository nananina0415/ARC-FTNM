"""Windows에서 PureDOOM SDL 예제를 빌드하고 둠 셰어웨어를 실행한다."""

import argparse
import subprocess
import sys
from pathlib import Path


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--languages", default="korean,english",
                        help="쉼표로 나눈 언어 목록 또는 all")
    args = parser.parse_args()

    source_dir = Path(__file__).resolve().parent
    repo_dir = source_dir.parent.parent.parent
    if (repo_dir / "nnix-os/CMakeLists.txt").is_file():
        build_dir = repo_dir / "build" / "puredoom-windows"
    else:
        build_dir = source_dir / "build-windows"
    executable = build_dir / "examples" / "SDL" / "pd_sdl_example.exe"
    wad = source_dir / "doom1.wad"

    subprocess.run(
        [
            "cmake", "-S", source_dir, "-B", build_dir, "-G", "Ninja",
            "-DPUREDOOM_BUILD_SDL_EXAMPLE=ON",
            f"-DDOOM_LANGUAGES={args.languages}",
            "-DCMAKE_POLICY_VERSION_MINIMUM=3.5",
            f"-DPython3_EXECUTABLE={sys.executable}",
        ],
        check=True,
    )
    subprocess.run(
        ["cmake", "--build", build_dir, "--target", "pd_sdl_example"],
        check=True,
    )
    return subprocess.run([executable, "-iwad", wad, "-config", ".doomrc"],
                          cwd=build_dir).returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
