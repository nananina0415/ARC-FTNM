"""Build C-Dogs SDL for MMIX and stage its files for an NNIX SD card."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
from tempfile import TemporaryDirectory
from urllib.request import urlretrieve

from run import APP_DIR, BUILD_ROOT, SOURCE_DIR, file_sha256, prepare_release


ARC_DIR = APP_DIR.parents[1]
BUILD_DIR = BUILD_ROOT / "cdogs-fpga"
DEPENDENCIES = BUILD_ROOT / "cdogs-mmix-deps"
RELEASES = (
    ("libsdl-org/SDL", "release-2.26.4", "SDL2-2.26.4",
     "1a0f686498fb768ad9f3f80b39037a7d006eac093aad39cb4ebcc832a8887231"),
    ("libsdl-org/SDL_mixer", "release-2.6.3", "SDL2_mixer-2.6.3",
     "7a6ba86a478648ce617e3a5e9277181bc67f7ce9876605eea6affd4a0d6eea8f"),
    ("libxmp/libxmp", "libxmp-4.7.4", "libxmp-lite-4.7.4",
     "d4b6108b6e8c7ecc106403bc4bab28fb46686867a7b5247567371ad557634c12"),
)


def prepare_source(repository, tag, name, checksum):
    archive_name = f"{name}.tar.gz"
    archive = DEPENDENCIES / archive_name
    if not archive.is_file() or file_sha256(archive) != checksum:
        url = f"https://github.com/{repository}/releases/download/{tag}/{archive_name}"
        with TemporaryDirectory(dir=DEPENDENCIES) as temporary:
            download = Path(temporary) / archive_name
            urlretrieve(url, download)
            if file_sha256(download) != checksum:
                raise ValueError(f"Incorrect SHA-256 for {archive_name}")
            download.replace(archive)
    directory = DEPENDENCIES / name
    if not directory.is_dir():
        with TemporaryDirectory(dir=DEPENDENCIES) as temporary:
            with tarfile.open(archive) as package:
                members = (member for member in package if member.isdir() or member.isfile())
                package.extractall(temporary, members=members, filter="data")
            (Path(temporary) / name).rename(directory)
    return directory


def replace_source(path, old, new):
    source = path.read_text(encoding="utf-8")
    if new in source:
        return
    if source.count(old) != 1:
        raise ValueError(f"Cannot apply the MMIX adaptation to {path}")
    path.write_text(source.replace(old, new), encoding="utf-8", newline="\n")


def prepare_dependencies():
    DEPENDENCIES.mkdir(parents=True, exist_ok=True)
    sdl, mixer, _ = [prepare_source(*release) for release in RELEASES]
    replace_source(sdl / "CMakeLists.txt", "project(SDL2 C CXX)", "project(SDL2 C)")
    replace_source(
        sdl / "CMakeLists.txt",
        "if (EMSCRIPTEN)\n    set(SDL_THREADS_DISABLED 1)",
        'if (EMSCRIPTEN OR CMAKE_SYSTEM_NAME STREQUAL "Generic")\n    set(SDL_THREADS_DISABLED 1)',
    )
    replace_source(
        sdl / "src/dynapi/SDL_dynapi.h",
        "#ifndef SDL_DYNAMIC_API\n#define SDL_DYNAMIC_API 1\n#endif",
        "#ifndef SDL_DYNAMIC_API\n#define SDL_DYNAMIC_API 0\n#endif",
    )
    replace_source(
        sdl / "src/video/dummy/SDL_nullvideo.c",
        "    mode.w = 1024;\n    mode.h = 768;",
        "    mode.w = 640;\n    mode.h = 480;",
    )
    framebuffer = sdl / "src/video/dummy/SDL_nullframebuffer.c"
    replace_source(
        framebuffer,
        '#include "SDL_nullframebuffer_c.h"',
        '#include "SDL_nullframebuffer_c.h"\n#include "nnix_backend.h"\n\n'
        "void cdogs_sdl_pump_audio(void);",
    )
    replace_source(framebuffer, "    static int frame_number;\n    SDL_Surface *surface;",
                   "    SDL_Surface *surface;\n    enum cdogs_nnix_result result;")
    replace_source(
        framebuffer,
        '''    /* Send the data to the display */
    if (SDL_getenv("SDL_VIDEO_DUMMY_SAVE_FRAMES")) {
        char file[128];
        SDL_snprintf(file, sizeof(file), "SDL_window%" SDL_PRIu32 "-%8.8d.bmp",
                     SDL_GetWindowID(window), ++frame_number);
        SDL_SaveBMP(surface, file);
    }
    return 0;''',
        '''    cdogs_sdl_pump_audio();
    result = cdogs_nnix_present(surface->pixels, surface->w, surface->h,
                                surface->pitch / sizeof(Uint32));
    return result == CDOGS_NNIX_ERROR ? SDL_SetError("NNIX display error") : 0;''',
    )
    replace_source(
        mixer / "CMakeLists.txt",
        "        find_package(libxmp-lite REQUIRED)",
        "        if(NOT TARGET libxmp-lite::libxmp-lite)\n"
        "            find_package(libxmp-lite REQUIRED)\n"
        "        endif()",
    )


def find_compiler(requested):
    if requested:
        return Path(requested).resolve(strict=True)
    for name in ("mmix-knuth-mmixware-gcc", "mmix-gcc"):
        compiler = shutil.which(name)
        if compiler:
            return Path(compiler)
    prebuilt = ARC_DIR / "mmix-fpga/.tools/doom-audit/prebuilt/mmix/bin/mmix-gcc.exe"
    if prebuilt.is_file():
        return prebuilt
    raise FileNotFoundError("MMIX GCC with Newlib is required. Use --compiler.")


def stage_files():
    stage = BUILD_DIR / "sd"
    assets = stage / "cdogs"
    for directory in ("data", "dogfights", "graphics", "missions", "music", "sounds"):
        shutil.copytree(SOURCE_DIR / directory, assets / directory, dirs_exist_ok=True,
                        ignore=shutil.ignore_patterns("*.blend"))
    shutil.copy2(SOURCE_DIR / "COPYING", assets)
    shutil.copy2(BUILD_DIR / "cdogs.app", stage)
    return stage


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", help="MMIX GCC executable with Newlib")
    parser.add_argument("--protoc", help="Host protoc executable")
    args = parser.parse_args()
    compiler = find_compiler(args.compiler)
    protoc = args.protoc or shutil.which("protoc")
    if not protoc and sys.platform == "win32":
        protoc = prepare_release(
            "protocolbuffers/protobuf", "v21.12", "protoc-21.12-win64.zip", "protoc-21.12-win64",
            "71852a30cf62975358edfcbbff93086e8857a079c8e4d6904881aa968d65c7f9",
        ) / "bin/protoc.exe"
    if not protoc:
        parser.error("Host protoc is required. Use --protoc.")
    prepare_dependencies()
    subprocess.run([
        "cmake", "-S", SOURCE_DIR, "-B", BUILD_DIR, "-G", "Ninja",
        "-DCMAKE_SYSTEM_NAME=Generic", "-DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY",
        "-DCMAKE_POLICY_VERSION_MINIMUM=3.5", "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_C_COMPILER={compiler.as_posix()}",
        f"-DCMAKE_ASM_COMPILER={compiler.as_posix()}",
        f"-DCMAKE_PROJECT_cdogs-sdl_INCLUDE={(APP_DIR / 'port/mmix_game.cmake').as_posix()}",
        f"-DCDOGS_MIX_DEPS={DEPENDENCIES.as_posix()}",
        f"-DPROTOBUF_PROTOC_EXECUTABLE={Path(protoc).resolve().as_posix()}",
    ], check=True)
    subprocess.run(["cmake", "--build", BUILD_DIR, "--target", "cdogs_app"], check=True)
    print(stage_files())


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except (OSError, ValueError) as error:
        sys.exit(str(error))
