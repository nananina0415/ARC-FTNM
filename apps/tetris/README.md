# 테트리스

10×24 보드에서 일곱 종류의 블록을 쌓아 빈칸 없는 줄을 없앤다. 제거한 줄 10개마다 레벨이 오르고 낙하가 빨라진다. 다음 블록과 착지 위치를 확인할 수 있고, 현재 블록은 고정하기 전까지 한 번 보관하거나 교환할 수 있다.

블록은 일곱 종류를 하나씩 담아 섞은 주머니에서 차례로 뽑는다. 주머니가 비면 일곱 종류를 다시 섞는다.

| 동작 | NNIX 스틱과 버튼 | Windows 키보드 |
|---|---|---|
| 좌우 이동 | ← / → | ← / → |
| 천천히 내리기 | ↓ | ↓ |
| 즉시 떨어뜨리기 | ↑ | ↑ 또는 Space |
| 시계 / 반시계 회전 | A / B | X 또는 Enter / Z 또는 Esc |
| 홀드 | C | C 또는 Shift |
| 일시정지 | P | P |
| 메뉴 선택 | ↑ / ↓ | ↑ / ↓ |
| 확인 / 뒤로 | A / B | Enter / Esc |

방향과 회전·홀드 버튼을 누르고 있으면 일정 간격으로 입력이 반복된다. 메뉴에서는 방향 이동과 이름 자판의 입력·삭제를 반복할 수 있다. 일시정지와 메뉴 확정은 누를 때 한 번만 처리한다.

게임 보드는 중앙에 있다. 왼쪽에는 홀드, 레벨, 점수, 상위 10개 점수를 표시한다. 현재 점수가 순위에 들면 해당 행을 흰색으로 표시한다. 오른쪽에는 다음 블록 6개와 경과 시간을 표시한다. 새 블록이 나오면 대기열이 위로 밀리고, 맨 위의 블록부터 나온다. 일시정지 시간은 경과 시간에서 제외한다.

타이틀에는 순위, 이름, 점수를 10행에 표시한다. 판을 마칠 때 상위 10위에 들면 이름을 최대 12자까지 입력할 수 있다. 동점일 때는 먼저 기록한 점수가 앞선다.

이름은 스틱으로 자판을 이동해 A로 입력하고, B로 지우고, W로 기록한다. X를 누르면 이 판의 기록을 취소한다. 자판의 `ABC` 또는 `한글`로 언어를 전환한다. Windows에서는 이름을 직접 타이핑할 수도 있고, 방향키와 Tab으로 화면 자판을 사용할 수 있다. Backspace는 삭제, Enter는 기록, Esc는 취소다.

기록 파일 `TETRIS0.DAT`와 `TETRIS1.DAT`는 NNIX에서는 게임 폴더에, Windows에서는 실행 디렉터리에 저장한다. 이름이 없는 기존 점수는 이름 칸에 `-`로 표시한다.

## Windows

ARC-FTNM 루트에서 실행한다. CMake, Ninja, MinGW-w64 GCC와 저장소의 SDL 서브모듈이 필요하다.

```powershell
python apps/tetris/run.py
```

`--build-only`를 붙이면 ARC-FTNM 저장소의 `build/tetris-desktop/tetris.exe`를 빌드한다.

## NNIX

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=toolchain/mmix.cmake -DCMAKE_C_FLAGS=-std=gnu11 -DCMAKE_BUILD_TYPE=Release
cmake --build build --target tetris
```

`build/apps/tetris/tetris.app`와 `tetris.NOTICE`를 SD 카드의 `/tetris.app/`에 복사하고 NNIX 메뉴에서 `tetris`를 실행한다.

## 음악

`res/bgm.mid`를 반복 재생하고 화면이 바뀌면 곡의 처음부터 시작한다. 기본값은 마지막 음이 끝난 직후 다음 반복을 시작하며, CMake 옵션 `-DTETRIS_BGM_LOOP_AFTER_LAST_NOTE=OFF`를 지정하면 MIDI 트랙 끝까지 재생한 뒤 반복한다.

타이틀 또는 일시정지 메뉴의 설정에서 좌우 입력으로 음악 볼륨을 0~100% 범위에서 조절한다. 0%는 음소거이며, 실행 중에는 화면을 바꾸거나 새 게임을 시작해도 설정한 음량을 유지한다.

사용된 midi 파일 출처
테토리스 https://onlinesequencer.net/4435806
레반폴카 https://onlinesequencer.net/5112124
테트리스 https://bitmidi.com/tetris-tetris-main-theme-mid
