"""타이세이(taisei-kr 포크) Windows판을 빌드하고 실행한다.

MMIX판과 비교하는 용도로 OpenGL 렌더러를 쓰고, 소리는 SDL 오디오로 낸다(Opus 라이브러리는 Meson wrap으로 받는다). 컴파일러와 Ninja는 MSYS2 UCRT64를 쓰고,
Meson은 빌드 폴더에 받는다. 결과는 저장소의 build/taisei-desktop/에 둔다.
번역 파일(.mo)은 빌드 폴더의 po/에 만들어지고, 실행할 때 그 폴더를 게임의 언어 폴더로 연결한다.
언어는 --lang으로 고르며 기본은 한국어다.
"""

import argparse
import os
from pathlib import Path
import subprocess
import sys


APP_DIR = Path(__file__).resolve().parent
SOURCE_DIR = APP_DIR / "taisei-kr"
REPO_DIR = APP_DIR.parents[1]
BUILD_DIR = REPO_DIR / "build" / "taisei-desktop"
TOOLS_DIR = REPO_DIR / "build" / "taisei-build-tools"
MSYS_BIN = Path("C:/msys64/ucrt64/bin")
MESON = "meson>=1.8,<2"
# 포크의 subprojects/에 있는 심볼릭 링크(external/의 서브모듈을 가리킨다). Windows 체크아웃에서는 텍스트 파일이 된다
SUBPROJECT_LINKS = ("basis_universal", "koishi", "openlibm")
OPTIONS = (
    "-Dr_default=gl33", "-Dr_gl33=enabled", "-Dr_null=enabled", "-Dr_gles30=disabled", "-Dr_sdlgpu=disabled",
    "-Da_default=sdl", "-Da_sdl=enabled", "-Da_null=enabled",
    "-Dshader_transpiler=disabled", "-Duse_libcrypto=disabled", "-Ddocs=disabled", "-Dpackage_data=disabled",
    "-Db_lto=false",
)
# --lang 값과 운영체제 선호 언어(SDL_PREFERRED_LOCALES)로 넘길 값. 게임 설정의 언어가 system일 때 이 값을 따른다
LANGUAGES = {"ko": "ko_KR", "en": "en_US", "de": "de_DE", "fr_CA": "fr_CA", "zh_CN": "zh_CN"}


def environment():
    env = dict(os.environ)
    env["PATH"] = f"{MSYS_BIN}{os.pathsep}{env.get('PATH', '')}"
    env["PYTHONPATH"] = str(TOOLS_DIR)
    env["CC"] = (MSYS_BIN / "gcc.exe").as_posix()
    env["CXX"] = (MSYS_BIN / "g++.exe").as_posix()
    return env


def meson(env, *args):
    subprocess.run([sys.executable, "-m", "mesonbuild.mesonmain", *args], check=True, env=env)


def prepare_sources():
    if not (SOURCE_DIR / "external" / "koishi" / "meson.build").is_file():
        subprocess.run(["git", "-C", SOURCE_DIR, "submodule", "update", "--init", "--depth", "1"], check=True)
    for name in SUBPROJECT_LINKS:
        link = SOURCE_DIR / "subprojects" / name
        target = SOURCE_DIR / "external" / name
        if link.is_file():
            link.unlink()
        if not link.exists():
            subprocess.run(["cmd", "/c", "mklink", "/J", str(link), str(target)], check=True,
                           stdout=subprocess.DEVNULL)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-only", action="store_true", help="실행 파일과 번역 파일만 빌드")
    parser.add_argument("--lang", choices=LANGUAGES, default="ko", help="게임 언어 (기본: ko)")
    args = parser.parse_args()
    if sys.platform != "win32":
        parser.error("Windows에서 실행하는 스크립트입니다.")
    if not (MSYS_BIN / "g++.exe").is_file() or not (MSYS_BIN / "ninja.exe").is_file():
        parser.error(f"MSYS2 UCRT64의 gcc·g++와 ninja가 필요합니다: {MSYS_BIN}")

    env = environment()
    if not (TOOLS_DIR / "mesonbuild").is_dir():
        subprocess.run([sys.executable, "-m", "pip", "install", "--disable-pip-version-check", "--target", TOOLS_DIR,
                        MESON], check=True)
    prepare_sources()
    if (BUILD_DIR / "build.ninja").is_file():
        meson(env, "configure", BUILD_DIR, *OPTIONS)
    else:
        meson(env, "setup", BUILD_DIR, SOURCE_DIR, *OPTIONS)
    meson(env, "compile", "-C", BUILD_DIR, "taisei:executable", "taisei-gmo")
    if args.build_only:
        return 0

    env["TAISEI_RES_PATH"] = str(SOURCE_DIR / "resources")
    env["TAISEI_LOCALE_PATH"] = str(BUILD_DIR / "po")
    env["SDL_PREFERRED_LOCALES"] = LANGUAGES[args.lang]
    return subprocess.run([BUILD_DIR / "src" / "taisei.exe"], env=env, cwd=REPO_DIR).returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
