"""Windows용 한글 둠포트를 빌드하고 실행한다."""

import argparse
import subprocess
import sys
from pathlib import Path


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--languages", default="korean,english",
                        help="쉼표로 나눈 언어 목록 또는 all")
    args = parser.parse_args()
    doom_dir = Path(__file__).resolve().parent
    workspace = doom_dir.parents[2]
    build_dir = workspace / "build" / "doom-desktop"
    executable = build_dir / "PureDOOM" / "examples" / "SDL" / "pd_sdl_example.exe"
    wad = doom_dir / "freedoom-0.13.0" / "freedoom1.wad"

    subprocess.run(
        [
            "cmake", "-S", doom_dir / "desktop", "-B", build_dir, "-G", "Ninja",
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
    return subprocess.run([executable, "-iwad", wad], cwd=workspace).returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
