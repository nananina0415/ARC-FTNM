"""C-Dogs SDL을 라즈베리 파이(nnix-on-pi)용으로 빌드하고 게임 폴더(/cdogs.app/)에 둘 파일을 모은다.

nnix-on-pi/build.sh가 런타임과 zig cc 감싼 스크립트를 만든 뒤 부른다. SDL2·SDL2_mixer·libxmp-lite는 MMIX 빌드와 같은
소스(build_mmix.prepare_dependencies)를 쓴다. nanopb 생성기용 protoc(linux-x86_64)과 Python protobuf는 빌드 폴더에 받는다.
"""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from urllib.request import urlretrieve
from zipfile import ZipFile

from build_mmix import DEPENDENCIES, prepare_dependencies
from run import APP_DIR, BUILD_ROOT, SOURCE_DIR, file_sha256


TOOLS = BUILD_ROOT / "cdogs-pi-tools"
PROTOC = ("v21.12", "protoc-21.12-linux-x86_64.zip",
          "3a4c1e5f2516c639d3079b1586e703fc7bcfa2136d58bda24d1d54f949c315e8")
# protoc 21.12와 짝인 Python protobuf
PROTOBUF = "protobuf==4.21.12"
ASSET_FOLDERS = ("data", "dogfights", "graphics", "missions", "music", "sounds")


def prepare_protoc():
    tag, name, checksum = PROTOC
    directory = TOOLS / name.removesuffix(".zip")
    protoc = directory / "bin/protoc"
    if protoc.is_file():
        return protoc
    TOOLS.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=TOOLS) as temporary:
        archive = Path(temporary) / name
        urlretrieve(f"https://github.com/protocolbuffers/protobuf/releases/download/{tag}/{name}", archive)
        if file_sha256(archive) != checksum:
            raise ValueError(f"Incorrect SHA-256 for {name}")
        with ZipFile(archive) as package:
            package.extractall(Path(temporary) / "unpacked")
        (Path(temporary) / "unpacked").rename(directory)
    protoc.chmod(0o755)
    return protoc


def prepare_protobuf():
    directory = TOOLS / "python"
    if not (directory / "google/protobuf").is_dir():
        subprocess.run([sys.executable, "-m", "pip", "install", "--quiet", "--target", directory, PROTOBUF],
                       check=True)
    return directory


def stage_files(build_dir):
    stage = build_dir / "sd/cdogs.app"
    for directory in ASSET_FOLDERS:
        shutil.copytree(SOURCE_DIR / directory, stage / directory, dirs_exist_ok=True,
                        ignore=shutil.ignore_patterns("*.blend"))
    shutil.copy2(SOURCE_DIR / "COPYING", stage)
    shutil.copy2(build_dir / "src/cdogs.app", stage)
    return stage


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=Path)
    parser.add_argument("--runtime", required=True, type=Path, help="libnnix_pi.a")
    parser.add_argument("--sysroot", required=True, type=Path, help="alsa-lib이 있는 Alpine aarch64 sysroot")
    parser.add_argument("--tools", required=True, type=Path, help="zigcc·zigar·zigranlib이 있는 폴더")
    args = parser.parse_args()
    build_dir = args.build_dir.resolve()
    prepare_dependencies()
    protoc = prepare_protoc()
    environment = {**os.environ, "PYTHONPATH": str(prepare_protobuf())}
    # Generic: MMIX 빌드와 같은 SDL 구성(dummy 비디오, 플랫폼 장치 없음)을 고른다
    subprocess.run([
        "cmake", "-S", SOURCE_DIR, "-B", build_dir,
        "-DCMAKE_SYSTEM_NAME=Generic", "-DCMAKE_SYSTEM_PROCESSOR=aarch64",
        "-DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY",
        "-DCMAKE_POLICY_VERSION_MINIMUM=3.5", "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_C_COMPILER={args.tools / 'zigcc'}",
        f"-DCMAKE_AR={args.tools / 'zigar'}",
        f"-DCMAKE_RANLIB={args.tools / 'zigranlib'}",
        f"-DCMAKE_PROJECT_cdogs-sdl_INCLUDE={(APP_DIR / 'port/pi_game.cmake').as_posix()}",
        f"-DCDOGS_MIX_DEPS={DEPENDENCIES.as_posix()}",
        f"-DPROTOBUF_PROTOC_EXECUTABLE={protoc}",
        f"-DNNIX_PI_RUNTIME={args.runtime}",
        f"-DNNIX_PI_SYSROOT={args.sysroot}",
    ], check=True, env=environment)
    subprocess.run(["cmake", "--build", build_dir, "--target", "cdogs_app", "-j", str(os.cpu_count() or 1)],
                   check=True, env=environment)
    print(stage_files(build_dir))


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except (OSError, ValueError) as error:
        sys.exit(str(error))
