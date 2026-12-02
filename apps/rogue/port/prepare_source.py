"""빌드 디렉터리에 포트용 Rogue 소스를 생성한다."""

import argparse
import filecmp
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


PORT_DIR = Path(__file__).resolve().parent
SOURCE_DIR = PORT_DIR.parent / "modern-rogue-kr"
BUILD_FILES = ("configure", "configure.ac", "config.h.in", "config.guess", "config.sub", "install-sh",
               "Makefile.in", "Makefile.std")
SOURCE_FOLDERS = ("src", "res", "tools", "tests", "docs/manual")


def prepare_source(destination):
    destination = destination.resolve()
    if destination.is_relative_to(SOURCE_DIR) or SOURCE_DIR.is_relative_to(destination):
        raise ValueError("포트용 소스는 별도의 빌드 디렉터리에 생성해야 합니다.")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="rogue-source-", dir=destination.parent) as temporary:
        tree = Path(temporary)
        for name in BUILD_FILES:
            (tree / name).write_bytes((SOURCE_DIR / name).read_bytes().replace(b"\r\n", b"\n"))
        for folder in SOURCE_FOLDERS:
            shutil.copytree(SOURCE_DIR / folder, tree / folder,
                            ignore=shutil.ignore_patterns("__pycache__", "*.o", "*.obj"))
        for path in (tree / "src").rglob("*"):
            if path.suffix in (".c", ".h", ".def"):
                path.write_bytes(path.read_bytes().replace(b"\r\n", b"\n"))
        subprocess.run(
            ["git", "apply", "--no-index", "--whitespace=nowarn", PORT_DIR / "rogue.patch"],
            cwd=tree, env={**os.environ, "GIT_CEILING_DIRECTORIES": str(tree.parent)}, check=True,
        )
        for name in ("desktop_input.h", "joystick.h"):
            shutil.copyfile(PORT_DIR / name, tree / "src/platform" / name)
        for path in tree.rglob("*"):
            if path.is_file():
                target = destination / path.relative_to(tree)
                if not target.is_file() or not filecmp.cmp(path, target, shallow=False):
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(path, target)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    prepare_source(parser.parse_args().destination)
