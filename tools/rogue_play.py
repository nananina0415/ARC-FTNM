"""Rogue에 키를 순서대로 보내고, 다음 입력을 기다릴 때의 화면을 UTF-8 텍스트로 기록한다."""

import argparse
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO_ROOT / "apps/rogue"))

from build import BUILD_ROOT, HOST_TARGET, build


PLAY_ROOT = BUILD_ROOT / "rogue-play"
NAMED_KEYS = {"space": " ", "enter": "\n", "esc": "\x1b", "tab": "\t", "backspace": "\b",
              "left": "\x1c", "down": "\x1d", "up": "\x1e", "right": "\x1f"}


def main():
    if not sys.stdout.isatty():
        sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--keys", default="", help="게임 키 문자열. 예: ea<space>, <enter>, <esc>")
    parser.add_argument("--seed", type=int, default=2026, help="던전 생성 시드 (기본값 2026)")
    parser.add_argument("--grid", action="store_true", help="디버그 g 키를 활성화한다")
    parser.add_argument("--image", action="store_true", help="화면 모양을 비교할 BMP도 저장한다")
    args = parser.parse_args()
    keys = re.sub(r"<([a-z]+)>", lambda token: NAMED_KEYS.get(token[1], token[0]), args.keys)
    if not keys.isascii() or "\0" in keys:
        parser.error("--keys에는 ASCII 키만 입력하세요.")
    if not 0 <= args.seed <= 2**31 - 1:
        parser.error("--seed는 0에서 2147483647 사이여야 합니다.")
    if not HOST_TARGET:
        parser.error("지원하는 데스크톱 타깃에서 실행하세요.")

    executable = build(HOST_TARGET, if_needed=True, build_root=PLAY_ROOT)
    sessions = PLAY_ROOT / "sessions"
    sessions.mkdir(parents=True, exist_ok=True)
    session = Path(tempfile.mkdtemp(prefix="play-", dir=sessions))
    env = os.environ.copy()
    env.pop("ROGUEOPTS", None)
    env.update(SDL_VIDEODRIVER="dummy",
               ROGUE_DEBUG="1" if args.grid else "0",
               ROGUE_REPLAY_DIRECTORY=str(session),
               ROGUE_REPLAY_KEYS=keys,
               ROGUE_REPLAY_IMAGES="1" if args.image else "0",
               ROGUE_REPLAY_SEED=str(args.seed))
    print(f"화면 저장 위치 {session}", flush=True)
    result = subprocess.run([executable], cwd=session, env=env, timeout=60)
    for index, capture in enumerate(sorted(session.glob("*.txt"))):
        action = repr(keys[index]) if index < len(keys) else "입력 완료"
        print(f"=== {capture.name}  {action} ===")
        print(capture.read_text(encoding="utf-8"), end="")
    return result.returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except (OSError, subprocess.TimeoutExpired) as error:
        sys.exit(str(error))
