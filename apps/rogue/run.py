"""Rogue 포트의 데스크톱판 또는 NNIX판을 실행한다."""

import argparse
import os
import subprocess
import sys

from build import BUILD_ROOT, add_target_argument, build, check_host


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    add_target_argument(parser)
    parser.add_argument("--debug", action="store_true", help="g 격자 표시와 F1 타일 확인방을 지원하는 데스크톱 모드")
    parser.add_argument("--runner", help="nnix .app 경로를 인자로 받는 MMIX 실행 도구")
    args = parser.parse_args()
    check_host(args.target)
    if args.runner and args.target != "mmix":
        parser.error("--runner는 MMIX 타깃에서 사용하세요.")
    if args.debug and args.target == "mmix":
        parser.error("--debug는 데스크톱 타깃에서 사용하세요.")

    if args.target == "mmix":
        executable = build(args.target, if_needed=True)
        if args.runner:
            return subprocess.run([args.runner, executable]).returncode
        print(f"{executable} 파일을 SD 카드 루트에 복사하고 nnix 메뉴에서 rogue를 선택하세요.")
        return 0

    executable = build(args.target, if_needed=True)
    env = {**os.environ, "ROGUE_DEBUG": "1"} if args.debug else None
    previous_data_dir = BUILD_ROOT / f"rogue-{args.target}"
    data_dir = previous_data_dir if (previous_data_dir / "rogue.scr").is_file() else executable.parent
    return subprocess.run([executable], cwd=data_dir, env=env).returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except OSError as error:
        sys.exit(str(error))
