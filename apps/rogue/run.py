"""대상 플랫폼의 Rogue를 실행한다."""

import argparse
import os
import subprocess
import sys

from build import add_target_argument, build, check_host, executable_path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    add_target_argument(parser)
    parser.add_argument("--debug", action="store_true", help="g 키로 격자 표시를 사용할 수 있는 데스크톱 모드")
    parser.add_argument("--runner", help="nnix .app 경로를 인자로 받는 MMIX 실행 도구")
    args = parser.parse_args()
    check_host(args.target)
    if args.runner and args.target != "mmix":
        parser.error("--runner는 MMIX 타깃에서 사용하세요.")
    if args.debug and args.target == "mmix":
        parser.error("--debug는 데스크톱 타깃에서 사용하세요.")

    if args.target == "mmix":
        executable = executable_path(args.target)
        if not executable.is_file():
            executable = build(args.target)
        if args.runner:
            return subprocess.run([args.runner, executable]).returncode
        print(f"{executable} 파일을 SD 카드 루트에 복사하고 nnix 메뉴에서 rogue를 선택하세요.")
        return 0

    executable = build(args.target, if_needed=True)
    env = {**os.environ, "ROGUE_DEBUG": "1"} if args.debug else None
    return subprocess.run([executable], cwd=executable.parent, env=env).returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except OSError as error:
        sys.exit(str(error))
