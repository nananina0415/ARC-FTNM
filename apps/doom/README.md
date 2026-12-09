# doom-mmix

ARC-FTNM FPGA 컴퓨터에서 DOOM을 실행하는 포팅.  
[Daivuk/PureDOOM](https://github.com/Daivuk/PureDOOM)을 바탕으로 부동소수점 연산을 제거한 [PureDOOM-Global](https://github.com/nananina0415/PureDOOM-Global)를 사용하며, MMIX CPU와 PA100T-EDU 보드에 맞게 HAL을 구현했다.

## 파일 구조

```
apps/doom/
├── src/
│   ├── main.c             — FPGA 빌드 진입점 (HAL 콜백 구현)
│   ├── test_on_sim.c      — mmixware 시뮬레이터 빌드 진입점
│   ├── test_stdio.c       — libc stdio 동작 검증용 독립 테스트
│   ├── panel_input.h      — Windows·FPGA 공용 조이스틱 입력 매핑
│   ├── sdl_panel_input.h  — Windows SDL의 HID 조이스틱 연결
│   ├── panel_textentry.h  — 이름 입력용 화면 자판과 언어별 자판 선택
│   ├── panel_hangul.h     — 한글 자판의 자모 조합
│   ├── control_text.h     — 패널 조작 안내와 확인·취소 문구
│   ├── patch_panel_menu.h — 패널의 스틱 좌우 설정
│   └── patch_puredoom.h   — MMIX 빅엔디언 버그 패치 (m_swap.h 직후 삽입)
├── desktop/               — Windows 조이스틱 포트의 CMake 진입점
├── PureDOOM/              — PureDOOM-Global 포크 (Git subtree, GPL v2)
│   └── thirdparty/SDL/    — 데스크톱 예제용 SDL3 (Git 서브모듈)
├── PureDOOM_kr.md         — 원본 PureDOOM 리드미 한국어 번역
├── freedoom-0.13.0/       — Freedoom WAD 패키지 (BSD 3-Clause)
│   ├── freedoom1.wad      — Phase 1 (Doom 1 호환, 36레벨)
│   └── freedoom2.wad      — Phase 2 (Doom 2 호환, 32레벨)
├── check-fp.sh            — MMIX 바이너리에서 부동소수점 명령어 검출
├── gen_puredoom_h.py      — PureDOOM.h 재생성 스크립트 (패치 삽입)
├── run.py                 — Windows 조이스틱 포트 빌드 및 실행
├── notice-map.json        — 라이선스 고지 매핑
├── LICENSE                — GPL v2
└── CMakeLists.txt
```

## 빌드

### FPGA 빌드 (nnix-os 경유 실행)

루트 CMake로 nnix-os와 함께 통합 빌드된다. 빌드 결과를 SD 카드의 `/doom/doom.engine`에 두고 각 게임의 `.link.app`에서 실행 파일로 지정한다. NNIX 메뉴에는 게임별 폴더 이름이 표시된다.
FPGA 빌드는 커널 라이브러리(`nnix-os/kernel`)를 정적 링크해 파일·장치 함수를 직접 호출한다.

```sh
# 루트 디렉토리에서
cmake -B build -DCMAKE_TOOLCHAIN_FILE=toolchain/mmix.cmake
cmake --build build
```

출력: `build/apps/doom/doom` (nnix 실행파일). 링크 결과 `doom.elf`를 `tools/mkexe.py`가 변환한다. 같은 빌드에서 `build/nnix-os/nnix.os`와 BIOS ROM `build/nnix-os/rom/rom.bin`도 나온다.

### 시뮬레이터 빌드

호스트 GCC로 빌드해 mmixware 시뮬레이터 또는 네이티브 실행 환경에서 테스트한다.  
50 프레임 렌더 후 `frame.ppm`을 출력하고 종료한다.

```sh
cmake -B build/doom-sim -S apps/doom -DMMIX_SIM=ON
cmake --build build/doom-sim
./build/doom-sim/doom
```

### 데스크톱 SDL 예제

`PureDOOM/examples/SDL/`은 Windows 등에서 실행할 수 있는 SDL3 예제다. SDL3는 `ARC-FTNM`의 서브모듈이며, 예제를 빌드하려면 저장소 루트에서 다음 명령으로 소스를 받는다.

```sh
git submodule update --init -- apps/doom/PureDOOM/thirdparty/SDL
```

키보드·마우스로 셰어웨어를 실행하려면 저장소 루트에서 `python apps/doom/PureDOOM/run.py`를 사용한다. 조이스틱을 사용하는 Windows 빌드는 [Windows에서 조이스틱 포트 실행](#windows에서-조이스틱-포트-실행)을 참고한다.

### PureDOOM.h 재생성

`gen_puredoom_h.py`는 PureDOOM 포크 소스(`PureDOOM/src/DOOM`)를 단일 헤더로 합치고 `m_swap.h` 직후에 `src/patch_puredoom.h`를 붙인다. Windows·FPGA 빌드는 `--panel`을 전달해 패널 조작 안내, 스틱 설정, 화면 자판을 포함한다. CMake는 생성한 헤더를 각 빌드 디렉터리에 둔다.

### PureDOOM 포크 수정 사항

원본 [Daivuk/PureDOOM](https://github.com/Daivuk/PureDOOM)에서 포크한  
`nananina0415/PureDOOM-Global`에는 아래 변경이 적용되어 있다.  
`apps/doom/PureDOOM`은 이 포크를 git subtree로 가져온 것이다. 포크 수정은 이 저장소에서 커밋한 뒤 subtree push로 포크에 반영하며,
`src/DOOM`과 단일 헤더 `PureDOOM.h`를 함께 고친다.

- **부동소수점 제거**: MMIX 코어에 FPU가 없으므로 float 연산 제거
- **`-iwad` 지원**: `D_DoomMain()`에서 `-iwad <파일>` 인자를 처리.  
  파일이 존재하면 파일명으로 gamemode를 결정하고 `IdentifyVersion()`을 건너뜀.  
  파일이 없으면 `I_Error`로 즉시 중단. 인자가 없으면 기존 자동 탐색.
- **오류 메시지 경로 제거**: `Z_ChangeTag` 오류 메시지가 `__FILE__`(빌드 절대 경로) 대신 줄 번호만 출력.
- **선택 기능 매크로**: 정의하지 않으면 원본 동작. 자세한 내용은 [포크 README](PureDOOM/README.md).
  이 앱은 `CMakeLists.txt`에서 아래를 모두 정의하고, `DOOM_LETTERBOX_*`는 모니터를 정했을 때와 파이 빌드에서 정의한다(출력 해상도 절).

  | 매크로 | 동작 |
  |---|---|
  | `DOOM_USE_VGA_SIZE` | 640×480 프레임버퍼 |
  | `DOOM_DOUBLE_BUFFER` | 프레임버퍼 두 개를 번갈아 반환 |
  | `DOOM_AUTOMAP_PAUSE` | 자동 지도가 열려 있는 동안 게임 진행 멈춤 (싱글플레이) |
  | `DOOM_AUTOMAP_NO_FOLLOW` | 자동 지도 따라가기 없음, 직접 이동만 |
  | `DOOM_WEAPON_CYCLE` | 이전/다음 무기 전환 키 (`[` / `]`), 탄약 없는 무기는 건너뜀 |
  | `DOOM_SCOREBOARD` | 타이틀과 자동 데모의 맵별 점수 순위표 |

## MMIX 포팅 핵심

### 빅엔디언 패치 (`patch_puredoom.h`)

PureDOOM의 `m_swap.h`는 빅엔디언 환경에서 `DOOM_LE32(x)`를 아래처럼 정의한다.

```c
#define DOOM_LE32(x) (long)SwapLONG((unsigned long)(x))
```

MMIX에서 `unsigned long`은 64비트이므로 음수 `int` 값이 `0xFFFFFFFF…` 로 sign-extend되고,  
`SwapLONG`이 상위 32비트의 `0xFF`를 결과에 혼합시켜 WAD 파싱이 깨진다.

패치는 `DOOM_LE32`/`SHORT`를 `undef` 후, `unsigned int`로 마스킹한 올바른 버전으로 재정의한다.

```c
#undef DOOM_LE32
#undef SHORT
static inline int   doom_le32(unsigned int x)  { /* 바이트 스왑 */ }
static inline short doom_le16(unsigned short x) { /* 바이트 스왑 */ }
#define DOOM_LE32(x)  doom_le32((unsigned int)(x))
#define SHORT(x) doom_le16((unsigned short)(x))
```

FPGA 링크 스크립트는 `libc/crtn.s`가 예약한 전역 레지스터를 레지스터 초기값 섹션의 끝에 둔다. GCC가 사용하는 `$247`~`$254`를 이 영역에 배치한다.

### 출력 해상도

DOOM 내부 렌더는 320×200이고, HDMI 출력은 640×480이다.

- FPGA에 프레임 변환기(`mmix-fpga/pseudo/frame/frame.pseudo`)가 있으면 `sys_video_indexed_open()`이 돌려준 원본 창을 `doom_set_screen()`으로 게임 화면에 쓴다. 매 프레임 글자 상자를 다음 출력 버퍼에 그리고 마스크 창에 표시한 뒤(`doom_draw_text_boxes()`), 조준점을 원본 창에 그려 `sys_video_indexed_present()`로 팔레트와 함께 넘긴다. 팔레트 변환, 확대, 레터박스, 출력 버퍼 쓰기와 화면 전환은 변환기가 한다.
- 이때 렌더 가속기(`mmix-fpga/pseudo/render/`)가 있으면(`sys_render_open()`) `doom_set_render_funcs()`로 기둥·span·어둡게 하기를 가속기에 넘기고, `doom_init()` 뒤 colormap 표를 가속기에 올린다. 가속기가 받지 못하는 명령(colormap 표 밖, DDR 밖의 원본)은 PureDOOM이 CPU로 그린다.
- 변환기가 없으면 PureDOOM의 `DOOM_USE_VGA_SIZE`로 확대한 640×480 프레임버퍼(`DOOM_FRAMEBUFFER_WIDTH` / `DOOM_FRAMEBUFFER_HEIGHT`)를 `sys_video_present()`로 낸다. `DOOM_DOUBLE_BUFFER`로 버퍼 두 개를 번갈아 내보낸다.

게임 루프는 회차마다 지난 회차 뒤 흐른 시간(1/35초 tic 수, 최대 4)만큼 tic을 돌리고 화면을 한 번 그려 낸다. 게임 속도가 실제 시간과 같고, 한 회차가 1/35초보다 길면 한 화면 사이에 tic이 여러 개 진행된다. 새 tic이 지나지 않았으면 기다린다.

모니터를 정하지 않으면 게임 화면이 480줄 전체를 쓴다(세로 1.2배, 4:3 화면에서 원래 비율). 640×480을 4:3이 아닌 패널에 꽉 채워 늘리는 모니터는 `MONITOR`로 정해 빌드한다.

```sh
cmake -B build -DCMAKE_TOOLCHAIN_FILE=toolchain/mmix.cmake -DMONITOR=dell-1708fp
```

`drivers/monitor.cmake`가 `drivers/monitor-<이름>/spec.h`를 찾고, 이 앱은 그 파일을 강제 포함해 `DOOM_LETTERBOX_LEFT/TOP/RIGHT/BOTTOM`을 스펙의 `MONITOR_LETTERBOX_*`로 정한다. 스펙이 4:3 그림 높이와 모니터가 가리는 가장자리로 네 값을 계산하고, 게임 화면은 왼쪽·위에서 시작해 오른쪽·아래에서 멈춘다. Dell 1708FP는 왼쪽 1, 위 15, 오른쪽 0, 아래 15다.

파이 빌드(nnix-on-pi)는 `MONITOR` 대신 `nnix-on-pi/include/nnix_pi_monitor.h`의 모니터 스펙으로 같은 네 값을 정한다. 런타임의 8비트 화면 변환에는 `src/platform_pi.c`가 시작할 때 `nnix_pi_video_letterbox()`로 같은 값을 알린다.

### HAL 콜백 (`src/main.c`)

| 콜백 | 구현 방식 |
|---|---|
| `getenv` | `HOME` → `"."` 고정 (doomrc 미존재 시 I_Error 방지) |
| `gettime` | 커널의 `sys_gettime()` → `timer_get()`이 FPGA 타이머(블록 34)의 부팅 이후 경과 시간을 돌려준다 |
| `print` | 초기화 중 출력은 게임 폴더의 `doom.log`에 저장한다 |
| 파일 I/O | `DOOM_IMPLEMENT_FILE_IO`: libc → 커널 `sys_f*()` → FatFs + SD 카드 SPI |
| malloc | `DOOM_IMPLEMENT_MALLOC`: 커널 힙 할당기 (`kernel/mem.c`) |

### 오디오

- **음악 (OPL3):** 시작할 때 WAD의 GENMIDI lump를 커널 `sys_midi_patches()`로 넘기고, `doom_tick_midi()` 반환값(MIDI 단문 메시지)을 커널 `sys_midi_write()`로 전달한다. 커널(`nnix-os/kernel/midi.c`)이 GENMIDI 악기로 OPL3 레지스터 쓰기로 바꾼다. 게임 루프마다 지난 호출 뒤 흐른 시간(커널 타이머)만큼 140 Hz MIDI 틱을 진행한다(한 번에 최대 35틱).
- **효과음 (PCM):** `doom_get_sound_buffer()`로 믹서 버퍼를 받아 커널 `sys_audio_write()`로 FPGA PCM DMA에 전달.

### 입력 (USB HID 조이스틱)

커널의 `usb_joystick()`(`nnix-os/kernel/device/usb.h`)로 HID 조이스틱 상태(스틱 축, 버튼 비트)를 읽는다.

아래 내용은 이 앱이 가정하는 조이스틱 구성과 매핑이다.
조이스틱은 스틱 하나와 버튼 10개로, 작은 버튼 2개 `p` `m`, 큰 버튼 4개씩 두 줄(윗줄 `w` `x` `y` `z`, 아랫줄 `a` `b` `c` `d`)이다.
버튼 비트는 `usb.h`의 `JOY_BTN_*`이다.

| 비트 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|---|
| 버튼 | a | b | c | d | w | x | y | z | p | m |

`panel_input.h`는 화면 상태에 따라 버튼을 다른 키로 보낸다. FPGA의 `src/main.c`와 Windows의 `sdl_panel_input.h`에서 같은 매핑을 사용한다.

| 입력 | 게임 | 자동 지도 (게임 멈춤) | 메뉴 |
|---|---|---|---|
| 스틱 ↑ ↓ | ↑ ↓ (전진/후진) | ↑ ↓ (지도 이동) | ↑ ↓ (항목 이동) |
| 스틱 ← → | 좌·우회전 (기본값) | 지도 이동 | 설정 변경 |
| `C` / `D` | 좌우 이동(스틱 좌우가 좌우 이동이면 회전) | `C`: 전체 지도 | |
| `A` | 발사 | 확대 | 선택·확인 |
| `B` | 달리기 | 축소 | 뒤로·취소 |
| `W` | 상호작용 | 격자 | |
| `X` | 누르고 있는 동안 스틱 좌우 동작 전환 | 위치 표시 | |
| `Y` / `Z` | 이전·다음 무기 | `Y`: 표시 지우기 | |
| `M` | 지도 열기 | 지도 닫기 | 메뉴 닫기 |
| `P` | 메뉴 열기 | 메뉴 열기 | 정지 메뉴 닫기·취소 |

타이틀에서는 `M` 또는 `A`로 메뉴를 열고, 최상위 메뉴에서 `B` 또는 `M`으로 닫는다. 하위 메뉴에서 `B`를 누르면 한 단계 뒤로 간다. 메뉴 하단에는 **A: 확인  B: 취소**를 표시한다.

설정의 **스틱 좌우 동작**에서 회전과 좌우 이동 중 하나를 고른다. 기본값은 회전이고, `X`를 누른 동안에는 좌우 이동한다. 좌우 이동으로 설정하면 `X`를 누른 동안 회전한다. `C` / `D`는 늘 스틱 좌우와 반대 동작(스틱이 회전이면 좌우 이동, 좌우 이동이면 회전)을 한다. 선택은 둠 설정 파일의 `panel_stick_strafe`에 저장되며, **조작법** 화면에 현재 설정이 표시된다.

- 키 이벤트는 버튼 상태가 바뀔 때만 보낸다.
- 화면 상태가 바뀌는 순간 눌려 있던 입력은 뗄 때까지 무시한다. 예를 들어 발사 버튼을 누른 채 메뉴를 열어도 메뉴 항목이 선택되지 않는다.
- 패널을 읽지 못하면 눌려 있던 키를 모두 뗀다.
- 단축키(F1~F11)와 숫자키 무기 선택은 패널에 매핑하지 않는다.

### 스코어보드와 이름 입력

타이틀과 자동 데모의 스코어보드에서 스틱 좌우로 맵을 고르고, 상하로 순위를 스크롤한다. 맵별 상위 10개 기록의 이름, 난이도, 시간, 점수를 표시한다. 점수 계산과 파일 규칙은 [PureDOOM 스코어보드](PureDOOM/README.md#스코어보드)를 참고한다.

기록에 이름을 붙이거나 세이브 슬롯에 이름을 입력할 때 화면 자판을 사용한다. 스틱으로 글자를 고르고 `A`로 입력하고 `B`로 지운다. `W`는 완료, `X`는 취소다. 한글 자판에서는 **ABC**와 **한글** 칸으로 자판을 오간다.

화면 자판은 설정에서 선택한 언어의 자판을 사용한다. 전용 자판이 없는 언어에서는 영어 자판을 사용하며, 영어 자판은 표시 언어 목록과 별개로 모든 포트 빌드에 포함된다. 현재 제공되는 자판은 한국어와 영어다.

### Windows에서 조이스틱 포트 실행

Windows SDL 빌드는 FPGA 포트와 같은 설정과 조작법을 사용한다. 저장소 루트에서 다음 명령으로 한국어 빌드를 만든다.

```pwsh
cmake -S apps/doom/desktop -B build/doom-desktop -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build/doom-desktop
```

빌드한 `pd_sdl_example.exe`에 `-iwad <WAD 경로>`를 넘겨 실행한다. 포트 빌드(Windows·FPGA·파이)는 옵션 없이 한국어를 기본으로 영어를 함께 넣는다. 포함할 언어를 바꾸려면 `DOOM_LANGUAGES`(예: `english`, `all`)를 지정한다. 목록의 첫 언어가 기본 언어이며, `all`은 등록된 모든 언어를 포함한다. 두 언어 이상 포함하면 **설정 → 언어**에서 바꿀 수 있다.

`python apps/doom/run.py`는 포트를 빌드하고 Freedoom Phase 1을 실행한다. `--languages all`처럼 포함할 언어를 지정할 수 있고, 생략하면 기본 언어 목록으로 빌드한다. 이 스크립트의 실행 작업 디렉터리는 저장소의 상위 폴더이며, 점수 파일도 그곳에 저장된다.

## WAD 파일

### IWAD 선택

SD 카드의 `/doom/`에 `doom.engine`과 사용할 WAD를 둔다. 게임별 폴더에 다음 내용을 한 줄로 담은 런처를 둔다.

| 런처 파일 | 내용 |
|---|---|
| `/doom.app/doom.link.app` | `/doom/doom.engine -iwad /doom/doom1.wad` |
| `/freedoom.app/freedoom.link.app` | `/doom/doom.engine -iwad /doom/freedoom1.wad` |
| `/freedoom2.app/freedoom2.link.app` | `/doom/doom.engine -iwad /doom/freedoom2.wad` |

세이브와 점수는 런처가 있는 폴더에 저장된다. 예를 들어 Freedoom Phase 2는 `/freedoom2.app/`에 세이브 슬롯과 `doom-1.10-e788cdd7.points0` 및 `doom-1.10-e788cdd7.points1`을 둔다.

### 지원 WAD

| 파일명 | gamemode | 내용 |
|---|---|---|
| `doom1.wad` | shareware | DOOM 1 쉐어웨어 (에피소드 1) |
| `doom.wad` | registered | DOOM 1 등록판 (에피소드 1~3) |
| `doomu.wad` | retail | Ultimate DOOM (에피소드 1~4) |
| `doom2.wad` | commercial | DOOM 2 |
| `plutonia.wad` | commercial | Final DOOM: Plutonia |
| `tnt.wad` | commercial | Final DOOM: TNT Evilution |
| `freedoom1.wad` | retail | Freedoom Phase 1 (BSD, 자유 배포) |
| `freedoom2.wad` | commercial | Freedoom Phase 2 (BSD, 자유 배포) |

## 라이선스

둠 포트와 PureDOOM-Global 엔진 코드는 [GPL v2](LICENSE)를 따른다. 데스크톱 예제용 SDL3는 [Zlib 라이선스](PureDOOM/thirdparty/SDL/LICENSE.txt)를 따른다.

VGA 텍스트 박스에 사용하는 GNU Unifont 17.0.05의 BDF 원본은 [PureDOOM/res](PureDOOM/res/unifont-17.0.05.bdf)에 있다. 원본과 여기서 생성한 비트맵 데이터에는 [SIL Open Font License 1.1](PureDOOM/licenses/Unifont-OFL.txt)이 적용된다. 빌드 시 [notice-map.json](notice-map.json)의 Unifont 항목이 둠의 `NOTICE`에 포함된다.

빌드는 고지 파일을 빌드 폴더의 둠 앱 폴더에 `NOTICE`라는 이름으로 만든다(FPGA는 `build/apps/doom/NOTICE`, 파이는 nnix-on-pi 빌드 폴더의 `cmake/apps/doom/NOTICE`). SD에는 엔진과 같은 폴더에 `/doom/doom.NOTICE`로 둔다.
