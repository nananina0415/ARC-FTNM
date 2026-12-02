"""모던로그 데스크톱판을 실행한다."""

import argparse
import os
import subprocess
import sys

from build import build


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--debug", action="store_true", help="g 격자 표시와 F1 타일 확인방")
    args = parser.parse_args()
    executable = build(if_needed=True)
    env = {**os.environ, "ROGUE_DEBUG": "1"} if args.debug else None
    return subprocess.run([executable], cwd=executable.parent, env=env).returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except OSError as error:
        sys.exit(str(error))
