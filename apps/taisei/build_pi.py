"""타이세이를 NNIX on PI용으로 빌드하고 SD에 복사할 앱 폴더를 모은다."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory


APP_DIR = Path(__file__).resolve().parent
SOURCE_DIR = APP_DIR / "taisei-kr"
PI_DIR = APP_DIR / "pi"
REPO_DIR = APP_DIR.parents[1]
SUBPROJECT_LINKS = ("basis_universal", "koishi", "openlibm")
OPTIONS = (
    "-Dr_null=enabled", "-Dr_gl33=disabled", "-Dr_gles30=disabled", "-Dr_sdlgpu=disabled",
    "-Da_default=sdl", "-Da_null=enabled", "-Da_sdl=enabled",
    "-Dshader_transpiler_dxbc=disabled", "-Dvalidate_glsl=disabled",
    "-Duse_libcrypto=disabled", "-Dgamemode=disabled", "-Ddocs=disabled", "-Dallocator=libc",
    "-Dinstall_freedesktop=disabled", "-Dinstall_relocatable=enabled", "-Dpackage_data=enabled",
    "-Db_lto=false", "-Db_pie=true", "-Dkoishi:impl=fcontext",
    "--prefix=/",
)
BUILD_TARGETS = ("taisei:executable", "00-taisei.zip:custom", "10-l10n.zip:custom")


def prepare_subprojects():
    for name in SUBPROJECT_LINKS:
        source = SOURCE_DIR / "external" / name
        link = SOURCE_DIR / "subprojects" / name
        if not (source / "meson.build").is_file():
            raise ValueError(f"서브모듈 소스가 필요합니다. {source}")
        if link.is_file() and link.read_text(encoding="utf-8").strip() == f"../external/{name}":
            link.unlink()
        if not link.exists():
            link.symlink_to(f"../external/{name}", target_is_directory=True)


def write_machine_paths(build_dir, args):
    paths = {
        "tools": args.tools.resolve(),
        "platform_dir": PI_DIR,
        "sysroot": args.sysroot.resolve(),
        "runtime": args.runtime.resolve(),
        "pi_headers": REPO_DIR / "nnix-on-pi/include",
        "kernel_headers": REPO_DIR / "nnix-os/kernel",
    }
    kmsdrm = args.renderer == "gles20"
    config = "[constants]\n" + "".join(f"{name} = {str(path)!r}\n" for name, path in paths.items())
    config += f"\n[properties]\nnnix_pi_kmsdrm = {str(kmsdrm).lower()}\n"
    path_file = build_dir / ("paths-gles20.ini" if kmsdrm else "paths.ini")
    if not path_file.exists() or path_file.read_text(encoding="utf-8") != config:
        path_file.write_text(config, encoding="utf-8")
    return path_file


def renderer_options(renderer):
    meson_options = (SOURCE_DIR / "meson_options.txt").read_text(encoding="utf-8")
    if renderer == "gles20" and "'r_gles20'" not in meson_options:
        raise ValueError("타이세이 포크에 r_gles20 렌더러 옵션이 필요합니다.")

    options = [f"-Dr_default={renderer}"]
    fallbacks = ["sdl3", "zlib"]
    if renderer == "gles20":
        options.append("-Dshader_transpiler=enabled")
        fallbacks += ["glslang", "spirv-cross-c-shared"]
    else:
        options.append("-Dshader_transpiler=disabled")
    options.append("--force-fallback-for=" + ",".join(fallbacks))
    for backend in ("nnix", "gles20"):
        if f"'r_{backend}'" in meson_options:
            status = "enabled" if renderer == backend else "disabled"
            options.append(f"-Dr_{backend}={status}")
    return options


def stage_files(build_dir, meson_dir):
    stage = build_dir / "sd/taisei.app"
    stage.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=build_dir) as destination:
        destination = Path(destination)
        subprocess.run([
            "meson", "install", "-C", meson_dir, "--no-rebuild",
            "--destdir", destination, "--tags", "resources",
        ], check=True)
        # 크래시 주소를 찾을 때는 Meson 빌드 폴더의 심볼이 있는 ELF를 사용한다.
        executable = meson_dir / "src/taisei"
        app = destination / "taisei.app"
        subprocess.run(["aarch64-linux-gnu-strip", "--strip-all", "-o", app, executable], check=True)
        shutil.copymode(executable, app)
        shutil.copytree(destination / "data", stage / "data", dirs_exist_ok=True)
        shutil.copy2(SOURCE_DIR / "COPYING.txt", stage)
        app.replace(stage / "taisei.app")
    return stage


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=Path)
    parser.add_argument("--runtime", type=Path, required=True, help="libnnix_pi.a")
    parser.add_argument("--sysroot", type=Path, required=True, help="ALSA·Mesa 개발 파일이 있는 Alpine aarch64 sysroot")
    parser.add_argument("--tools", type=Path, required=True, help="zigcc·zigar가 있는 폴더")
    parser.add_argument("--renderer", choices=("nnix", "null", "gles20"), default="nnix")
    args = parser.parse_args()
    build_dir = args.build_dir.resolve()
    build_dir.mkdir(parents=True, exist_ok=True)
    prepare_subprojects()
    paths = write_machine_paths(build_dir, args)
    meson_dir = build_dir / f"meson-{args.renderer}"
    configure = ["--reconfigure"] if (meson_dir / "meson-private/coredata.dat").is_file() else []
    sysroot = args.sysroot.resolve()
    # SDL의 CMake 검사도 Meson과 같은 파이용 pkg-config 메타데이터를 읽어야 한다.
    build_env = {
        **os.environ,
        "PKG_CONFIG_SYSROOT_DIR": str(sysroot),
        "PKG_CONFIG_LIBDIR": os.pathsep.join(str(sysroot / path) for path in (
            "usr/lib/pkgconfig", "usr/share/pkgconfig",
        )),
        "PKG_CONFIG_PATH": "",
    }
    subprocess.run([
        "meson", "setup", *configure, meson_dir, SOURCE_DIR,
        "--cross-file", paths, "--cross-file", PI_DIR / "aarch64-meson.ini",
        *OPTIONS, *renderer_options(args.renderer),
    ], check=True, env=build_env)
    subprocess.run(["meson", "compile", "-C", meson_dir, *BUILD_TARGETS], check=True, env=build_env)
    print(stage_files(build_dir, meson_dir))


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except (OSError, ValueError) as error:
        sys.exit(str(error))
