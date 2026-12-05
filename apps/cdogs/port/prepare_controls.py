import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


def main(source, destination, files):
    destination.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=destination.parent, prefix="cdogs-controls-") as temporary:
        tree = Path(temporary)
        for name in files:
            copy = tree / name
            copy.parent.mkdir(parents=True, exist_ok=True)
            copy.write_bytes((source / name).read_bytes().replace(b"\r\n", b"\n"))
        subprocess.run(
            ["git", "apply", "--no-index", "--whitespace=nowarn",
             Path(__file__).with_name("controls.patch").resolve()],
            cwd=tree, env={**os.environ, "GIT_CEILING_DIRECTORIES": str(tree.parent)},
            check=True,
        )
        for name in files:
            result = (tree / name).read_bytes()
            output = destination / name
            if not output.is_file() or output.read_bytes() != result:
                output.parent.mkdir(parents=True, exist_ok=True)
                output.write_bytes(result)


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3:])
