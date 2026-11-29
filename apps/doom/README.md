# doom-mmix

ARC-FTNM FPGA 컴퓨터에서 DOOM을 실행하는 포팅.  
[Daivuk/PureDOOM](https://github.com/Daivuk/PureDOOM)을 바탕으로 부동소수점 연산을 제거한 [PureDOOM-NoFloat](https://github.com/nananina0415/PureDOOM-NoFloat)를 사용하며, MMIX CPU와 PA100T-EDU 보드에 맞게 HAL을 구현했다.

## 파일 구조

```
apps/doom/
├── src/
│   ├── main.c             — FPGA 빌드 진입점 (HAL 콜백 구현)
│   ├── test_on_sim.c      — mmixware 시뮬레이터 빌드 진입점
│   ├── test_stdio.c       — libc stdio 동작 검증용 독립 테스트
│   └── patch_puredoom.h   — MMIX 빅엔디언 버그 패치 (m_swap.h 직후 삽입)
├── PureDOOM/              — PureDOOM-NoFloat 포크 (Git subtree, GPL v2)
│   └── thirdparty/SDL/    — 데스크톱 예제용 SDL3 (Git 서브모듈)
├── PureDOOM_kr.md         — 원본 PureDOOM 리드미 한국어 번역
├── freedoom-0.13.0/       — Freedoom WAD 패키지 (BSD 3-Clause)
│   ├── freedoom1.wad      — Phase 1 (Doom 1 호환, 36레벨)
│   └── freedoom2.wad      — Phase 2 (Doom 2 호환, 32레벨)
├── check-fp.sh            — MMIX 바이너리에서 부동소수점 명령어 검출
├── gen_puredoom_h.py      — PureDOOM.h 재생성 스크립트 (패치 삽입)
├── notice-map.json        — 라이선스 고지 매핑
├── LICENSE                — GPL v2
└── CMakeLists.txt
```

## 빌드

### FPGA 빌드 (nnix-os 경유 실행)

루트 CMake로 nnix-os와 함께 통합 빌드된다. 빌드 결과를 SD 카드 루트 디렉토리에 `이름.app`으로 두거나,
`.link.app`(아래 WAD 절)에서 실행파일로 지정하면 nnix-os 메뉴에서 실행할 수 있다.
BIOS ROM이 루트 디렉토리에서 시작 클러스터로 파일 크기를 찾으므로 실행파일과 `.link.app`은 루트에 둔다.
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
cmake -B apps/doom/build-sim -S apps/doom -DMMIX_SIM=ON
cmake --build apps/doom/build-sim
./apps/doom/build-sim/doom
```

### 데스크톱 SDL 예제

`PureDOOM/examples/SDL/`은 Windows 등에서 실행할 수 있는 SDL3 예제다. SDL3는 `ARC-FTNM`의 서브모듈이며, 예제를 빌드하려면 저장소 루트에서 다음 명령으로 소스를 받는다.

```sh
git submodule update --init -- apps/doom/PureDOOM/thirdparty/SDL
```

키보드·마우스로 셰어웨어를 실행하려면 저장소 루트에서 `python apps/doom/PureDOOM/run.py`를 사용한다. 조이스틱을 사용하는 Windows 빌드는 [Windows에서 조이스틱 포트 실행](#windows에서-조이스틱-포트-실행)을 참고한다.

### PureDOOM.h 재생성

`gen_puredoom_h.py`는 PureDOOM 포크 소스(`PureDOOM/src/DOOM`)를 단일 헤더로 합치면서  
`m_swap.h` 직후에 `src/patch_puredoom.h`를 삽입한다. `src/`에 원본과 같은 이름의 파일이 있으면 그 파일을 대신 쓴다(지금은 없다).  
CMake 빌드 시 자동으로 실행되며, 출력은 빌드 디렉토리에 생성된다(커밋된 `PureDOOM/PureDOOM.h`는 건드리지 않음).

### PureDOOM 포크 수정 사항

원본 [Daivuk/PureDOOM](https://github.com/Daivuk/PureDOOM)에서 포크한  
`nananina0415/PureDOOM-NoFloat`에는 아래 변경이 적용되어 있다.  
`apps/doom/PureDOOM`은 이 포크를 git subtree로 가져온 것이다. 포크 수정은 이 저장소에서 커밋한 뒤 subtree push로 포크에 반영하며,
`src/DOOM`과 단일 헤더 `PureDOOM.h`를 함께 고친다.

- **부동소수점 제거**: MMIX 코어에 FPU가 없으므로 float 연산 제거
- **`-iwad` 지원**: `D_DoomMain()`에서 `-iwad <파일>` 인자를 처리.  
  파일이 존재하면 파일명으로 gamemode를 결정하고 `IdentifyVersion()`을 건너뜀.  
  파일이 없으면 `I_Error`로 즉시 중단. 인자가 없으면 기존 자동 탐색.
- **오류 메시지 경로 제거**: `Z_ChangeTag` 오류 메시지가 `__FILE__`(빌드 절대 경로) 대신 줄 번호만 출력.
- **선택 기능 매크로**: 정의하지 않으면 원본 동작. 자세한 내용은 [포크 README](PureDOOM/README.md).
  이 앱은 `CMakeLists.txt`에서 아래를 모두 정의하고, `DOOM_LETTERBOX_*`는 모니터를 정했을 때만 정의한다(출력 해상도 절).

  | 매크로 | 동작 |
  |---|---|
  | `DOOM_USE_VGA_SIZE` | 640×480 프레임버퍼 |
  | `DOOM_DOUBLE_BUFFER` | 프레임버퍼 두 개를 번갈아 반환 |
  | `DOOM_AUTOMAP_PAUSE` | 자동 지도가 열려 있는 동안 게임 진행 멈춤 (싱글플레이) |
  | `DOOM_AUTOMAP_NO_FOLLOW` | 자동 지도 따라가기 없음, 직접 이동만 |
  | `DOOM_WEAPON_CYCLE` | 이전/다음 무기 전환 키 (`[` / `]`), 탄약 없는 무기는 건너뜀 |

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

### 출력 해상도

DOOM 내부 렌더는 320×200이고, HDMI 출력은 PureDOOM의 `DOOM_USE_VGA_SIZE`로 확대한 640×480 프레임버퍼(`DOOM_FRAMEBUFFER_WIDTH` / `DOOM_FRAMEBUFFER_HEIGHT`)다. `DOOM_DOUBLE_BUFFER`로 버퍼 두 개를 번갈아 내보낸다.

모니터를 정하지 않으면 게임 화면이 480줄 전체를 쓴다(세로 1.2배, 4:3 화면에서 원래 비율). 640×480을 4:3이 아닌 패널에 꽉 채워 늘리는 모니터는 `MONITOR`로 정해 빌드한다.

```sh
cmake -B build -DCMAKE_TOOLCHAIN_FILE=toolchain/mmix.cmake -DMONITOR=dell-1708fp
```

`drivers/monitor.cmake`가 `drivers/monitor-<이름>/spec.h`를 찾고, 이 앱은 그 파일을 강제 포함해 `DOOM_LETTERBOX_LEFT/TOP/RIGHT/BOTTOM`을 스펙의 `MONITOR_LETTERBOX_*`로 정한다. 스펙이 4:3 그림 높이와 모니터가 가리는 가장자리로 네 값을 계산하고, 게임 화면은 왼쪽·위에서 시작해 오른쪽·아래에서 멈춘다. Dell 1708FP는 왼쪽 1, 위 15, 오른쪽 0, 아래 15다.

### HAL 콜백 (`src/main.c`)

| 콜백 | 구현 방식 |
|---|---|
| `getenv` | `HOME` → `"."` 고정 (doomrc 미존재 시 I_Error 방지) |
| `gettime` | 커널의 `sys_gettime()` → `timer_get()`이 FPGA 타이머(블록 34)의 부팅 이후 경과 시간을 돌려준다 |
| 파일 I/O | `DOOM_IMPLEMENT_FILE_IO`: libc → 커널 `sys_f*()` → FatFs + SD 카드 SPI |
| malloc | `DOOM_IMPLEMENT_MALLOC`: 커널 힙 할당기 (`kernel/mem.c`) |

### 오디오

- **음악 (OPL3):** 시작할 때 WAD의 GENMIDI lump를 커널 `sys_midi_patches()`로 넘기고, `doom_tick_midi()` 반환값(MIDI 단문 메시지)을 커널 `sys_midi_write()`로 전달한다. 커널(`nnix-os/kernel/midi.c`)이 GENMIDI 악기로 OPL3 레지스터 쓰기로 바꾼다. 게임 루프(35Hz)에서 드레인.
- **효과음 (PCM):** `doom_get_sound_buffer()`로 믹서 버퍼를 받아 커널 `sys_audio_write()`로 FPGA PCM DMA에 전달.

### 입력 (USB HID 조이스틱)

커널의 `usb_joystick()`(`nnix-os/kernel/device/usb.h`)로 HID 조이스틱 상태(스틱 축, 버튼 비트)를 읽는다.

아래 내용은 이 앱이 가정하는 조이스틱 구성과 매핑이다.
조이스틱은 스틱 하나와 버튼 10개로, 작은 버튼 2개 `p` `m`, 큰 버튼 4개씩 두 줄(윗줄 `w` `x` `y` `z`, 아랫줄 `a` `b` `c` `d`)이다.
버튼 비트는 `usb.h`의 `JOY_BTN_*`이다.

| 비트 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|---|
| 버튼 | a | b | c | d | w | x | y | z | p | m |

`src/main.c`는 화면 상태(게임 / 자동 지도 / 메뉴)에 따라 버튼을 다른 키로 보낸다.

| 입력 | 게임 | 자동 지도 (게임 멈춤) | 메뉴 |
|---|---|---|---|
| 스틱 ↑ ↓ | ↑ ↓ (전진/후진) | ↑ ↓ (지도 이동) | ↑ ↓ (항목 이동) |
| 스틱 ← → | 좌·우회전 (기본값) | 지도 이동 | 설정 변경 |
| `C` / `D` | 좌우 이동 | `C`: 전체 지도 | |
| `A` | 발사 | 확대 | 선택·확인 |
| `B` | 달리기 | 축소 | 뒤로·취소 |
| `W` | 상호작용 | 격자 | |
| `X` | 누르고 있는 동안 스틱 좌우 동작 전환 | 위치 표시 | |
| `Y` / `Z` | 이전·다음 무기 | `Y`: 표시 지우기 | |
| `M` | 지도 열기 | 지도 닫기 | |
| `P` | 메뉴 열기 | 메뉴 열기 | 메뉴 닫기·취소 |

설정의 **스틱 좌우 동작**에서 회전과 좌우 이동 중 하나를 고른다. 기본값은 회전이고, `X`를 누른 동안에는 좌우 이동한다. 좌우 이동으로 설정하면 `X`를 누른 동안 회전한다. 선택은 둠 설정 파일의 `panel_stick_strafe`에 저장되며, **조작법** 화면에 현재 설정이 표시된다.

- 키 이벤트는 버튼 상태가 바뀔 때만 보낸다.
- 화면 상태가 바뀌는 순간 눌려 있던 입력은 뗄 때까지 무시한다. 예를 들어 발사 버튼을 누른 채 메뉴를 열어도 메뉴 항목이 선택되지 않는다.
- 패널을 읽지 못하면 눌려 있던 키를 모두 뗀다.
- 단축키(F1~F11)와 숫자키 무기 선택은 패널에 매핑하지 않는다.

### Windows에서 조이스틱 포트 실행

Windows SDL 빌드는 FPGA 포트와 같은 설정과 조작법을 사용한다. 저장소 루트에서 다음 명령으로 한국어 빌드를 만든다.

```pwsh
cmake -S apps/doom/desktop -B build/doom-desktop -DDOOM_LANGUAGES=korean,english -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build/doom-desktop
```

빌드한 `pd_sdl_example.exe`에 `-iwad <WAD 경로>`를 넘겨 실행한다. FPGA 빌드도 같은 `DOOM_LANGUAGES` 옵션을 쓴다. 목록의 첫 언어가 기본 언어이며, `all`은 등록된 모든 언어를 포함한다. 두 언어 이상 포함하면 **설정 → 언어**에서 바꿀 수 있다.

`python apps/doom/run.py --languages all`로도 언어 목록을 지정해 Windows 포트를 빌드하고 실행할 수 있다.

## WAD 파일

### IWAD 선택

nnix-os가 doom을 실행할 때 *.link.app 텍스트파일을 통해 `-iwad` 인자로 WAD 파일을 지정할 수 있다.

```
# DOOM.link.app 
doom.engine -iwad freedoom1.wad
```

SD 카드에 여러 *.link.app를 두어 엔진을 공유하면서 사용할 버전을 선택할 수 있다.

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

둠 포트와 PureDOOM-NoFloat 엔진 코드는 [GPL v2](LICENSE)를 따른다. 데스크톱 예제용 SDL3는 [Zlib 라이선스](PureDOOM/thirdparty/SDL/LICENSE.txt)를 따른다.

VGA 텍스트 박스에 사용하는 GNU Unifont 17.0.05의 BDF 원본은 [PureDOOM/res](PureDOOM/res/unifont-17.0.05.bdf)에 있다. 원본과 여기서 생성한 비트맵 데이터에는 [SIL Open Font License 1.1](PureDOOM/licenses/Unifont-OFL.txt)이 적용된다. 빌드 시 [notice-map.json](notice-map.json)의 Unifont 항목이 둠의 `NOTICE`에 포함된다.
