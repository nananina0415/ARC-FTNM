"""Windows용 한글 둠포트를 빌드하고 실행한다."""

import argparse
import subprocess
import sys
from pathlib import Path


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--languages",
                        help="쉼표로 나눈 언어 목록 또는 all (생략하면 CMake 기본값)")
    args = parser.parse_args()
    doom_dir = Path(__file__).resolve().parent
    repo_dir = doom_dir.parents[1]
    build_dir = repo_dir / "build" / "doom-desktop"
    executable = build_dir / "PureDOOM" / "examples" / "SDL" / "pd_sdl_example.exe"
    wad = doom_dir / "PureDOOM" / "doom1.wad"

    # 언어를 지정하지 않으면 캐시에 남은 값을 지워 CMakeLists의 기본값으로 빌드한다
    languages = f"-DDOOM_LANGUAGES={args.languages}" if args.languages else "-UDOOM_LANGUAGES"
    subprocess.run(
        [
            "cmake", "-S", doom_dir / "desktop", "-B", build_dir, "-G", "Ninja",
            languages,
            "-DCMAKE_POLICY_VERSION_MINIMUM=3.5",
            f"-DPython3_EXECUTABLE={sys.executable}",
        ],
        check=True,
    )
    subprocess.run(
        ["cmake", "--build", build_dir, "--target", "pd_sdl_example"],
        check=True,
    )
    return subprocess.run([executable, "-iwad", wad], cwd=repo_dir.parent).returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
