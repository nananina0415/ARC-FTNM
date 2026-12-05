"""C-Dogs SDL을 Windows에서 빌드하고 실행한다."""

import argparse
import filecmp
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from urllib.request import urlretrieve
from zipfile import ZipFile


APP_DIR = Path(__file__).resolve().parent
SOURCE_DIR = APP_DIR / "cdogs-sdl-kr"
BUILD_ROOT = APP_DIR.parents[2] / "build"
BUILD_DIR = BUILD_ROOT / "cdogs-windows"
DEPENDENCY_DIR = BUILD_ROOT / "cdogs-windows-deps"
MINGW_PLATFORM = "x86_64-w64-mingw32"
EXE_PATH = BUILD_DIR / "src" / "cdogs-sdl.exe"

ARC_968_GUID = "0300f020790000000600000000000000"
# ARC-968은 두 번째 축의 양수가 오른쪽, 첫 번째 축의 양수가 위쪽이다.
ARC_968_MAPPING = (
    f"{ARC_968_GUID},ARC-968,"
    "a:b0,b:b1,rightshoulder:b2,leftshoulder:b3,back:b8,start:b9,"
    "leftx:a1,lefty:a0~,platform:Windows,"
)


def prepare_release(repository, tag, archive_name, directory_name, sha256):
    directory = DEPENDENCY_DIR / directory_name
    if directory.is_dir():
        return directory

    DEPENDENCY_DIR.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=DEPENDENCY_DIR) as temporary:
        temporary = Path(temporary)
        archive = DEPENDENCY_DIR / archive_name
        if not archive.is_file() or file_sha256(archive) != sha256:
            archive = temporary / archive_name
            url = f"https://github.com/{repository}/releases/download/{tag}/{archive_name}"
            print(f"다운로드: {archive_name}", flush=True)
            urlretrieve(url, archive)
            if file_sha256(archive) != sha256:
                raise ValueError(f"다운로드한 파일의 SHA-256이 일치하지 않습니다: {archive_name}")

        unpacked = temporary / "unpacked"
        with ZipFile(archive) as package:
            package.extractall(unpacked)
        top_level = unpacked / directory_name
        (top_level if top_level.is_dir() else unpacked).rename(directory)
    return directory


def file_sha256(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def build(compiler):
    sdl = prepare_release(
        "libsdl-org/SDL", "release-2.26.4", "SDL2-devel-2.26.4-mingw.zip", "SDL2-2.26.4",
        "048651ccb286ab930b3a1269ff135ffbe258867d188485ec4d1f3c45d86e91e3",
    ) / MINGW_PLATFORM
    mixer = prepare_release(
        "libsdl-org/SDL_mixer", "release-2.6.3", "SDL2_mixer-devel-2.6.3-mingw.zip", "SDL2_mixer-2.6.3",
        "30c0a8edd1ad0b90d6d027e93c1a109416095d329b3ee7a187e6f314352b0da7",
    ) / MINGW_PLATFORM
    protobuf = prepare_release(
        "protocolbuffers/protobuf", "v21.12", "protoc-21.12-win64.zip", "protoc-21.12-win64",
        "71852a30cf62975358edfcbbff93086e8857a079c8e4d6904881aa968d65c7f9",
    )

    subprocess.run([
        "cmake", "-S", SOURCE_DIR, "-B", BUILD_DIR, "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_C_COMPILER={Path(compiler).as_posix()}",
        f"-DCMAKE_PROJECT_cdogs-sdl_INCLUDE={(APP_DIR / 'mingw.cmake').as_posix()}",
        f"-DSDL2_DIR={(sdl / 'lib/cmake/SDL2').as_posix()}",
        f"-DSDL2_mixer_DIR={(mixer / 'lib/cmake/SDL2_mixer').as_posix()}",
        f"-DPROTOBUF_PROTOC_EXECUTABLE={(protobuf / 'bin/protoc.exe').as_posix()}",
        f"-DCDOGS_DATA_DIR={SOURCE_DIR.as_posix()}/", "-DBUILD_TESTING=OFF",
    ], check=True)
    subprocess.run(["cmake", "--build", BUILD_DIR, "--target", "cdogs-sdl"], check=True)

    runtime_libraries = [sdl / "bin/SDL2.dll", mixer / "bin/SDL2_mixer.dll"]
    winpthread = Path(compiler).with_name("libwinpthread-1.dll")
    if winpthread.is_file():
        runtime_libraries.append(winpthread)
    for library in runtime_libraries:
        destination = EXE_PATH.with_name(library.name)
        if not destination.is_file() or not filecmp.cmp(library, destination, shallow=False):
            shutil.copy2(library, destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-only", action="store_true", help="게임을 실행하지 않고 빌드만 한다")
    parser.add_argument("--profile", action="store_true", help="화면 전환과 느린 프레임을 로그에 기록한다")
    args = parser.parse_args()

    if sys.platform != "win32":
        parser.error("Windows에서 실행하세요.")
    if not (SOURCE_DIR / "CMakeLists.txt").is_file():
        parser.error(f"C-Dogs SDL 소스가 없습니다: {SOURCE_DIR}")

    missing = [program for program in ("cmake", "ninja", "gcc") if not shutil.which(program)]
    if missing:
        parser.error(f"PATH에 필요한 빌드 도구가 없습니다: {', '.join(missing)}")

    build(shutil.which("gcc"))
    if args.build_only:
        print(EXE_PATH)
        return 0

    env = os.environ.copy()
    user_mapping = env.get("SDL_GAMECONTROLLERCONFIG")
    env["SDL_GAMECONTROLLERCONFIG"] = (
        f"{ARC_968_MAPPING}\n{user_mapping}" if user_mapping else ARC_968_MAPPING
    )
    env["CDOGS_STRAFE_CONTROLLER_GUID"] = ARC_968_GUID
    command = [EXE_PATH]
    if args.profile:
        log = BUILD_DIR / "frame-profile.log"
        print(f"프레임 로그: {log}", flush=True)
        command.extend(("--log=MAIN,DEBUG", f"--logfile={log}"))
    return subprocess.run(command, cwd=EXE_PATH.parent, env=env).returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except (OSError, ValueError) as error:
        sys.exit(str(error))
