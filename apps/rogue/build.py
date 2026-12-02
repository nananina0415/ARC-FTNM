"""데스크톱과 MMIX에서 실행할 Rogue 포트를 빌드한다."""

import argparse
import importlib.util
import os
from pathlib import Path
import subprocess
import sys

from port.prepare_source import prepare_source


APP_DIR = Path(__file__).resolve().parent
ARC_DIR = APP_DIR.parents[1]
BUILD_ROOT = ARC_DIR.parent / "build"
DESKTOP_ROOT = BUILD_ROOT / "rogue-port"
HOST_TARGET = {"win32": "windows", "linux": "linux", "darwin": "macos"}.get(sys.platform)
TARGETS = ("windows", "linux", "macos", "mmix")


def desktop_builder():
    spec = importlib.util.spec_from_file_location("modern_rogue_build", APP_DIR / "modern-rogue-kr/build.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def add_target_argument(parser):
    parser.add_argument("--target", choices=TARGETS, default=HOST_TARGET,
                        required=HOST_TARGET is None, help="포트 실행 환경 (기본값은 현재 OS)")


def executable_path(target, *, build_root=BUILD_ROOT):
    if target == "mmix":
        return build_root / "rogue-mmix" / "rogue.app"
    return desktop_builder().executable_path(target, build_root=build_root / DESKTOP_ROOT.name)


def check_host(target):
    if target != "mmix" and target != HOST_TARGET:
        raise SystemExit(f"{target} 데스크톱 타깃은 해당 운영체제에서 빌드하고 실행하세요.")


def build(target, map_tests=False, *, if_needed=False, build_root=BUILD_ROOT):
    check_host(target)
    if target == "mmix":
        if map_tests:
            raise SystemExit("맵 생성 테스트는 데스크톱에서 빌드하세요.")
        output = executable_path(target, build_root=build_root)
        directory = output.parent
        subprocess.run(["cmake", "-S", APP_DIR, "-B", directory, "-G", "Ninja",
                        f"-DCMAKE_TOOLCHAIN_FILE={ARC_DIR / 'toolchain/mmix.cmake'}",
                        f"-DPython3_EXECUTABLE={sys.executable}"], check=True)
        subprocess.run(["cmake", "--build", directory, "--target", "rogue_app"], check=True)
        return output

    output = executable_path(target, build_root=build_root)
    source_dir = output.parent / "source"
    prepare_source(source_dir)
    environment = {}
    if target == "windows":
        environment["SDL3_SOURCE_DIR"] = os.environ.get(
            "SDL3_SOURCE_DIR", str(ARC_DIR / "apps/doom/PureDOOM/thirdparty/SDL"))
        cached_pdcurses = BUILD_ROOT / "rogue-deps/ucrt64"
        if "PDCURSES_PREFIX" not in os.environ and (cached_pdcurses / "include/pdcurses/curses.h").is_file():
            environment["PDCURSES_PREFIX"] = str(cached_pdcurses)
    return desktop_builder().build(
        target, map_tests, if_needed=if_needed, build_root=build_root / DESKTOP_ROOT.name,
        source_dir=source_dir, environment=environment,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    add_target_argument(parser)
    parser.add_argument("--map-tests", action="store_true", help="맵 생성 테스트를 빌드하고 실행")
    args = parser.parse_args()
    try:
        print(build(args.target, args.map_tests))
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except OSError as error:
        sys.exit(str(error))
