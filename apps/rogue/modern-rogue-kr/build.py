"""모던로그 데스크톱 실행 파일을 빌드한다."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys


SOURCE_DIR = Path(__file__).resolve().parent
ARC_DIR = SOURCE_DIR.parent.parent.parent
BUILD_ROOT = SOURCE_DIR / "build"
if (ARC_DIR / "nnix-os/CMakeLists.txt").is_file():
    BUILD_ROOT = ARC_DIR / "build" / "modern-rogue-kr"
HOST_TARGET = {"win32": "windows", "linux": "linux", "darwin": "macos"}.get(sys.platform)
DEFAULT_PLAYER_NAME = "쿠러기"
DEPENDENCY_PATHS = ("PDCURSES_PREFIX", "SDL3_SOURCE_DIR")


def executable_path(target, *, build_root=BUILD_ROOT):
    return build_root / f"rogue-{target}" / ("rogue.exe" if target == "windows" else "rogue")


def write_build_input(path, content):
    if not path.is_file() or path.read_text(encoding="utf-8") != content:
        path.write_text(content, encoding="utf-8")


def windows_toolchain(env):
    gcc = shutil.which("gcc", path=env["PATH"])
    if not gcc:
        raise SystemExit("MSYS2 UCRT64 GCC를 PATH에 추가하세요.")
    prefix = Path(gcc).resolve().parents[1]
    shell = prefix.parent / "usr/bin/sh.exe"
    make = shell.with_name("make.exe")
    if not shell.is_file() or not make.is_file():
        raise SystemExit("MSYS2 UCRT64 GCC와 MSYS2 make가 필요합니다.")
    pdcurses = Path(env.get("PDCURSES_PREFIX", prefix)).resolve()
    if not (pdcurses / "include/pdcurses/curses.h").is_file():
        raise SystemExit("PDCurses를 설치하거나 PDCURSES_PREFIX를 지정하세요.")
    env["PATH"] = os.pathsep.join(map(str, (prefix / "bin", shell.parent,
                                           pdcurses / "bin", env["PATH"])))
    for variable, path in (("C_INCLUDE_PATH", pdcurses / "include/pdcurses"),
                           ("LIBRARY_PATH", pdcurses / "lib")):
        env[variable] = os.pathsep.join(filter(None, (str(path), env.get(variable))))
    env["CC"] = "gcc"
    env["CPPFLAGS"] = env.get("CPPFLAGS", "") + " -DPDC_WIDE -DPDC_FORCE_UTF8"
    return shell, make


def sdl3_flags(output_dir, env):
    source = env.get("SDL3_SOURCE_DIR")
    if source and HOST_TARGET == "windows":
        source = Path(source).resolve()
        build_dir = output_dir / "sdl"
        subprocess.run(["cmake", "-S", source, "-B", build_dir, "-G", "Ninja",
                        "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_C_COMPILER=gcc",
                        "-DSDL_SHARED=ON", "-DSDL_STATIC=OFF", "-DSDL_TEST_LIBRARY=OFF",
                        "-DSDL_TESTS=OFF", f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY={output_dir}"],
                       check=True, env=env)
        subprocess.run(["cmake", "--build", build_dir, "--target", "SDL3-shared"], check=True, env=env)
        for variable, path in (("C_INCLUDE_PATH", source / "include"), ("LIBRARY_PATH", build_dir)):
            env[variable] = os.pathsep.join(filter(None, (str(path), env.get(variable))))
        return "", "-lSDL3"

    def pkg_config(option):
        return subprocess.check_output(["pkg-config", option, "sdl3"], text=True, env=env).strip()

    flags = pkg_config("--cflags"), pkg_config("--libs")
    if HOST_TARGET == "windows":
        dll = Path(pkg_config("--variable=prefix")) / "bin/SDL3.dll"
        if dll.is_file() and dll != output_dir / dll.name:
            shutil.copy2(dll, output_dir / dll.name)
    return flags


def build_signature(source_dir, build_inputs):
    paths = [Path(__file__), *(source_dir / name for name in ("configure", "Makefile.in"))]
    for folder in ("src", "res", "tools"):
        paths.extend(path for path in (source_dir / folder).rglob("*")
                     if path.is_file() and "__pycache__" not in path.parts)
    digest = hashlib.sha256()
    for path in sorted(paths):
        metadata = path.stat()
        digest.update(f"{path}\n{metadata.st_size}\n{metadata.st_mtime_ns}\n".encode())
    digest.update(repr(build_inputs).encode())
    return digest.hexdigest()


def build(target=HOST_TARGET, map_tests=False, *, if_needed=False, build_root=BUILD_ROOT,
          source_dir=SOURCE_DIR, environment=None):
    if target is None or target != HOST_TARGET:
        raise SystemExit("데스크톱 빌드는 대상 운영체제에서 실행하세요.")
    source_dir = source_dir.resolve()
    output = executable_path(target, build_root=build_root).resolve()
    if map_tests:
        output = output.with_name("map-test" + output.suffix)
    directory = output.parent
    directory.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env.update(environment or {})
    dependency_record = directory / ".rogue-dependencies"
    if dependency_record.is_file():
        saved = json.loads(dependency_record.read_text(encoding="utf-8"))
        for key in DEPENDENCY_PATHS:
            if saved.get(key):
                env.setdefault(key, saved[key])
    env.setdefault("CFLAGS", "-O2 -std=gnu17")
    env.setdefault("CPPFLAGS", "")
    for key in DEPENDENCY_PATHS:
        if env.get(key):
            env[key] = str(Path(env[key]).resolve())
    inputs = tuple((key, env.get(key)) for key in ("CFLAGS", "CPPFLAGS", "LDFLAGS", *DEPENDENCY_PATHS))
    signature = build_signature(source_dir, inputs)
    record = directory / ".rogue-build"
    if if_needed and not map_tests and output.is_file() and record.is_file():
        expected = f"{signature} {output.stat().st_mtime_ns}\n"
        if record.read_text(encoding="ascii", errors="replace") == expected:
            if target != "windows" or (directory / "SDL3.dll").is_file():
                return output

    defaults = directory / "rogue-build-defaults.h"
    name = "".join(f"\\x{byte:02x}" for byte in DEFAULT_PLAYER_NAME.encode("utf-8"))
    write_build_input(defaults, f'#define ROGUE_DEFAULT_PLAYER_NAME "{name}"\n')
    maps = " ".join(f'"-ffile-prefix-map={path.as_posix()}=."'
                    for path in dict.fromkeys((Path.home(), source_dir, directory)))
    write_build_input(directory / "rogue-build.rsp", f"-include {defaults.name}\n{maps}\n")

    shell, make = "sh", "make"
    configure_args = []
    make_args = [f"PYTHON={Path(sys.executable).as_posix()}"]
    if target == "windows":
        shell, make = windows_toolchain(env)
        configure_args.append("--build=x86_64-w64-mingw32")
        make_args.append("LIBS=-lpdcurses_wincon -lwinmm")
    cflags, libs = sdl3_flags(directory, env)
    env["CPPFLAGS"] += " " + cflags
    make_args.append(f"SDL_LIBS={libs}")
    if env.get("LDFLAGS"):
        make_args.append(f"LDFLAGS={env['LDFLAGS']}")
    shutil.copy2(source_dir / "res/Unifont-OFL.txt", directory)
    configure = Path(os.path.relpath(source_dir / "configure", directory)).as_posix()
    subprocess.run([shell, configure, *configure_args], cwd=directory, env=env, check=True)
    subprocess.run([make, *make_args, "check" if map_tests else "rogue"],
                   cwd=directory, env=env, check=True)
    if not map_tests:
        record.write_text(f"{signature} {output.stat().st_mtime_ns}\n", encoding="ascii")
        dependencies = {key: env[key] for key in DEPENDENCY_PATHS if env.get(key)}
        if dependencies:
            write_build_input(dependency_record, json.dumps(dependencies) + "\n")
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--map-tests", action="store_true", help="맵 생성 테스트를 빌드하고 실행")
    args = parser.parse_args()
    try:
        print(build(map_tests=args.map_tests))
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except OSError as error:
        sys.exit(str(error))
