"""Windows용 한글 둠포트를 빌드하고 실행한다."""

import subprocess
import sys
from pathlib import Path


def main():
    doom_dir = Path(__file__).resolve().parent
    workspace = doom_dir.parents[2]
    build_dir = workspace / "build" / "doom-desktop"
    executable = build_dir / "PureDOOM" / "examples" / "SDL" / "pd_sdl_example.exe"
    wad = doom_dir / "PureDOOM" / "doom1.wad"

    subprocess.run(
        [
            "cmake", "-S", doom_dir / "desktop", "-B", build_dir, "-G", "Ninja",
            "-DDOOM_LANGUAGE_KOREAN=ON",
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
