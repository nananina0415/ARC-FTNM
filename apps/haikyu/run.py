"""하이큐 배구를 빌드하고 Windows에서 실행하거나 NNIX 실행 도구에 전달한다."""

import argparse
import subprocess
import sys

from build import PACK_NAME, add_build_arguments, build


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    add_build_arguments(parser)
    parser.add_argument("--runner", help="NNIX .app 경로를 인자로 받는 실행 도구")
    parser.add_argument("--build-only", action="store_true", help="실행 파일만 빌드")
    args = parser.parse_args()

    target = args.target or ("windows" if sys.platform == "win32" and not (args.runner or args.toolchain) else "mmix")
    if args.runner and target != "mmix":
        parser.error("--runner는 MMIX 빌드에 사용하세요.")
    executable = build(args.toolchain, args.build_dir, target=target)
    if args.build_only:
        print(executable)
        print(executable.with_name(PACK_NAME))
        return 0
    if target == "windows":
        return subprocess.run([executable], cwd=executable.parent).returncode
    if args.runner:
        return subprocess.run([args.runner, executable]).returncode

    print(f"SD 카드의 /{executable.name}/에 다음 두 파일을 복사하고 NNIX 메뉴에서 {executable.stem}를 선택하세요.")
    print(executable)
    print(executable.with_name(PACK_NAME))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except OSError as error:
        sys.exit(str(error))
