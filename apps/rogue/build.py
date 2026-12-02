"""대상 플랫폼에 맞춰 Rogue를 빌드한다."""

import argparse
import hashlib
import os
import shutil
import subprocess
import sys
from pathlib import Path


APP_DIR = Path(__file__).resolve().parent
ARC_DIR = APP_DIR.parents[1]
SOURCE_DIR = APP_DIR / "modern-rogue-kr"
BUILD_ROOT = ARC_DIR.parent / "build"
HOST_TARGET = {"win32": "windows", "linux": "linux", "darwin": "macos"}.get(sys.platform)
TARGETS = ("windows", "linux", "macos", "mmix")
DEFAULT_PLAYER_NAME = "쿠러기"


def add_target_argument(parser):
    parser.add_argument("--target", choices=TARGETS, default=HOST_TARGET,
                        required=HOST_TARGET is None, help="대상 플랫폼 (기본값은 현재 OS)")


def executable_path(target, *, build_root=BUILD_ROOT):
    filename = {"windows": "rogue.exe", "mmix": "rogue.app"}.get(target, "rogue")
    return build_root / f"rogue-{target}" / filename


def check_host(target):
    if target != "mmix" and target != HOST_TARGET:
        raise SystemExit(f"{target} 데스크톱 타깃은 해당 운영체제에서 빌드하고 실행하세요.")


def compiler_prefix_maps(directory):
    roots = dict.fromkeys((Path.home(), ARC_DIR.parent, directory.resolve()))
    return " ".join(f'"-ffile-prefix-map={root.as_posix()}=."' for root in roots)


def write_build_input(path, content):
    if not path.is_file() or path.read_text(encoding="utf-8") != content:
        path.write_text(content, encoding="utf-8")


def prepare_desktop_build(directory):
    name_bytes = "".join(f"\\x{byte:02x}" for byte in DEFAULT_PLAYER_NAME.encode("utf-8"))
    defaults = directory / "rogue-build-defaults.h"
    write_build_input(defaults, f'#define ROGUE_DEFAULT_PLAYER_NAME "{name_bytes}"\n')
    write_build_input(directory / "rogue-build.rsp",
                      f"-include {defaults.name}\n{compiler_prefix_maps(directory)}\n")


def windows_toolchain(env):
    gcc = shutil.which("gcc")
    if not gcc:
        raise SystemExit("MSYS2 UCRT64의 bin 폴더를 PATH에 추가하세요.")
    prefix = Path(gcc).resolve().parents[1]
    msys_bin = prefix.parent / "usr" / "bin"
    shell, make = msys_bin / "sh.exe", msys_bin / "make.exe"
    if not shell.is_file() or not make.is_file():
        raise SystemExit("MSYS2 UCRT64 GCC와 MSYS2 make가 필요합니다.")

    dependency = Path(env.get("PDCURSES_PREFIX", prefix)).resolve()
    if "PDCURSES_PREFIX" not in env and not (dependency / "lib/libpdcurses_wincon.a").is_file():
        dependency = BUILD_ROOT / "rogue-deps" / "ucrt64"
    if not all((dependency / name).is_file() for name in
               ("include/pdcurses/curses.h", "lib/libpdcurses_wincon.a")):
        raise SystemExit("pacman -S mingw-w64-ucrt-x86_64-pdcurses 로 설치하거나 "
                         "PDCURSES_PREFIX에 압축을 푼 ucrt64 경로를 지정하세요.")

    env["PATH"] = os.pathsep.join(map(str, (prefix / "bin", msys_bin, dependency / "bin", env["PATH"])))
    for variable, directory in (("C_INCLUDE_PATH", dependency / "include/pdcurses"),
                                ("LIBRARY_PATH", dependency / "lib")):
        env[variable] = os.pathsep.join(filter(None, (str(directory), env.get(variable))))
    env["CC"] = "gcc"
    env["CPPFLAGS"] = (env.get("CPPFLAGS", "") + " -DPDC_WIDE -DPDC_FORCE_UTF8").strip()
    return shell, make


def build_windows_sdl(directory, env):
    sdl_output = executable_path("windows").parent
    sdl_output.mkdir(parents=True, exist_ok=True)
    source = ARC_DIR / "apps/doom/PureDOOM/thirdparty/SDL"
    build_dir = sdl_output / "sdl"
    subprocess.run(["cmake", "-S", source, "-B", build_dir, "-G", "Ninja",
                    "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_C_COMPILER=gcc",
                    f"-DCMAKE_C_FLAGS_RELEASE=-O3 -DNDEBUG {compiler_prefix_maps(build_dir)}",
                    "-DSDL_SHARED=ON", "-DSDL_STATIC=OFF", "-DSDL_TEST_LIBRARY=OFF",
                    "-DSDL_TESTS=OFF", f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY={sdl_output}",
                    f"-DCMAKE_ARCHIVE_OUTPUT_DIRECTORY={sdl_output}"], check=True, env=env)
    subprocess.run(["cmake", "--build", build_dir, "--target", "SDL3-shared"], check=True, env=env)
    if directory != sdl_output:
        shutil.copy2(sdl_output / "SDL3.dll", directory)
    for variable, path in (("C_INCLUDE_PATH", source / "include"), ("LIBRARY_PATH", sdl_output)):
        env[variable] = os.pathsep.join((str(path), env[variable]))


def desktop_build_signature(directory):
    inputs = [Path(__file__), *(SOURCE_DIR / name for name in (
        "Makefile.in", "configure", "config.h.in", "config.guess", "config.sub",
        "res/Unifont-OFL.txt", "res/unifont_upper-17.0.05.hex",
    ))]
    for subdirectory in ("src", "tests", "tools"):
        inputs.extend(path for path in (SOURCE_DIR / subdirectory).rglob("*")
                      if path.suffix in (".c", ".h", ".py", ".def") and path.is_file())
    font = os.environ.get("UNIFONT_BDF")
    if font:
        inputs.append(directory / font)
    else:
        inputs.extend((ARC_DIR / "nnix-os/res").glob("unifont-*.bdf"))

    signature = hashlib.sha256()
    for path in sorted(inputs):
        signature.update(str(path).encode("utf-8"))
        signature.update(b"\0")
        signature.update(hashlib.sha256(path.read_bytes()).digest())
    return signature.hexdigest()


def build(target, map_tests=False, *, if_needed=False, build_root=BUILD_ROOT):
    check_host(target)
    if map_tests and target == "mmix":
        raise SystemExit("맵 생성 테스트는 데스크톱 Rogue에서 빌드하세요.")
    output = executable_path(target, build_root=build_root)
    make_target = "check" if map_tests else "rogue"
    if map_tests:
        output = output.with_name("map-test" + output.suffix)
    directory = output.parent
    build_record = directory / ".rogue-build"
    signature = None
    if target != "mmix" and not map_tests:
        signature = desktop_build_signature(directory)
        runtime_ready = target != "windows" or (directory / "SDL3.dll").is_file()
        if if_needed and runtime_ready and output.is_file() and build_record.is_file():
            previous = build_record.read_text(encoding="ascii", errors="replace")
            if previous == f"{signature} {output.stat().st_mtime_ns}\n":
                return output
    directory.mkdir(parents=True, exist_ok=True)
    if target == "mmix":
        subprocess.run(["cmake", "-S", APP_DIR, "-B", directory, "-G", "Ninja",
                        f"-DCMAKE_TOOLCHAIN_FILE={ARC_DIR / 'toolchain/mmix.cmake'}",
                        f"-DPython3_EXECUTABLE={sys.executable}"], check=True)
        subprocess.run(["cmake", "--build", directory, "--target", "rogue_app"], check=True)
    else:
        prepare_desktop_build(directory)
        env = os.environ.copy()
        env.setdefault("CFLAGS", "-O2 -std=gnu17")
        shell, make = "sh", "make"
        configure_args, make_args = [], [f"PYTHON={Path(sys.executable).as_posix()}"]
        if env.get("LDFLAGS"):
            make_args.append(f"LDFLAGS={env['LDFLAGS']}")
        if target == "windows":
            shell, make = windows_toolchain(env)
            build_windows_sdl(directory, env)
            configure_args.append("--build=x86_64-w64-mingw32")
            make_args.append("LIBS=-lpdcurses_wincon -lwinmm")
        else:
            sdl_flags = subprocess.check_output(["pkg-config", "--cflags", "sdl3"], text=True).strip()
            env["CPPFLAGS"] = (env.get("CPPFLAGS", "") + " " + sdl_flags).strip()
            sdl_libs = subprocess.check_output(["pkg-config", "--libs", "sdl3"], text=True).strip()
            make_args.append("SDL_LIBS=" + sdl_libs)
        shutil.copy2(SOURCE_DIR / "res/Unifont-OFL.txt", directory)
        configure = Path(os.path.relpath(SOURCE_DIR / "configure", directory)).as_posix()
        subprocess.run([shell, configure, *configure_args], cwd=directory, env=env, check=True)
        subprocess.run([make, *make_args, make_target], cwd=directory, env=env, check=True)
    if signature is not None:
        build_record.write_text(f"{signature} {output.stat().st_mtime_ns}\n", encoding="ascii")
    return output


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
