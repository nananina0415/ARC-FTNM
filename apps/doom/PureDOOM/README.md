# PureDOOM for Global Poor Porters

본 저장소는 PureDOOM의 포크입니다.

PureDOOM의 다국어 지원 기반을 마련하고, 기능이 부족한 CPU, MPU에서 동작할 수 있도록 합니다.

원본 PureDOOM에 관한건 아래를 참조.

[[원본 저장소](https://github.com/Daivuk/PureDOOM)] [[원본 리드미](./PureDOOM-README.md)]

## 지원 목표

- [x] 부동소수점 사용 코드 제거
- [x] 유니코드 지원
  - 폰트 해상도 때문에 640x480 해상도 사용
  - 폰트 레이어만 640x480이며, 그 외 그래픽은 320x200에서 업스케일링
  - [x] UTF-16 문자열 부분 지원. 2바이트짜리만 사용. 서로게이트 문자는 무시됨.
- [x] 다국어 번역을 위한 기반
  - [x] 한국어 번역
  - [x] 여러 번역본 파일 중 하나만 포함하는 빌드
  - [x] 여러 번역본을 포함하여 게임 내에서 언어 선택 가능한 빌드
- [x] 맵별 스코어보드

## 언어 선택

Windows에서 PureDOOM 폴더의 `python run.py`를 실행하면 한국어와 영어를 포함한 SDL 예제를 빌드하고 셰어웨어 `doom1.wad`를 엽니다. `python run.py --languages all`처럼 포함할 언어를 지정할 수 있습니다.

CMake에서 직접 설정할 때는 `-DDOOM_LANGUAGES=korean,english`를 사용합니다. 목록의 첫 언어가 기본 언어이며, 선택한 언어에 빠진 문구도 기본 언어에서 가져옵니다. `all`은 `src/DOOM/l_*.h`의 언어 팩을 모두 포함하며 영어를 기본으로 둡니다. CMake 옵션을 생략하면 영어로 빌드합니다.

두 언어 이상 포함한 빌드에서는 **설정 → 언어**에서 바꿀 수 있습니다. 선택은 설정 파일의 `language` 항목에 언어 ID로 저장됩니다.

단일 헤더를 직접 생성할 때는 `tools/`에서 `python3 gen_single_header.py --languages korean,english`를 실행합니다. 한국어를 포함한 헤더를 컴파일할 때는 `DOOM_USE_VGA_SIZE`를 정의합니다. 분리 소스는 `gen_languages.py`로 생성한 `doom_language_data.h`의 디렉터리를 포함 경로에 넣고 `DOOM_CONFIGURED_LANGUAGES`를 정의합니다.

SDL 예제는 기본적으로 VGA 출력과 Unifont를 사용합니다. 영어 메뉴에도 같은 글꼴을 사용합니다.

## 선택 기능 (컴파일 매크로)

컴파일할 때 매크로를 정의하면 켜지고, 정의하지 않으면 원본과 같게 동작합니다.
설명은 `src/DOOM/doom_config.h`에도 있습니다.

| 매크로 | 동작 |
|---|---|
| `DOOM_USE_VGA_SIZE` | `doom_get_framebuffer()`가 320×200 게임 화면을 최근접 방식으로 확대한 640×480 버퍼를 반환합니다. |
| `DOOM_LETTERBOX_LEFT`/`TOP`/`RIGHT`/`BOTTOM=n` | 프레임버퍼 가장자리 `n`화소를 검게 채웁니다. 게임 화면은 왼쪽·위에서 시작해 오른쪽·아래에서 멈추며, 세로는 남은 줄 수에 맞춰 늘리고 가로 배율은 그대로 둡니다. 정의하지 않은 값은 0입니다. 텍스트 박스의 게임 좌표도 이 영역 기준으로 바뀝니다. |
| `DOOM_DOUBLE_BUFFER` | `doom_get_framebuffer()`가 버퍼 두 개를 번갈아 반환합니다. 호출자가 직전 프레임을 읽는 동안 다음 프레임이 그 버퍼를 덮어쓰지 않습니다. |
| `DOOM_AUTOMAP_PAUSE` | 싱글플레이에서 자동 지도가 열려 있는 동안 게임 진행을 멈춥니다. 지도 이동·확대는 계속 동작합니다. |
| `DOOM_AUTOMAP_NO_FOLLOW` | 자동 지도 따라가기 모드를 쓰지 않습니다(`f` 키 무시). 지도는 열 때 플레이어 위치에서 시작하고 직접 이동합니다. |
| `DOOM_WEAPON_CYCLE` | 이전/다음 무기 전환 키를 추가합니다. 설정 이름은 `key_prevweapon`/`key_nextweapon`, 기본 키는 `[`/`]`입니다. |
| `DOOM_SCOREBOARD` | 타이틀과 자동 데모에 맵별 상위 10개 클리어 점수를 표시합니다. 기본값은 꺼짐이며 SDL 예제에서 CMake의 `-DDOOM_SCOREBOARD=ON`으로 켭니다. |

`DOOM_WEAPON_CYCLE`의 전환 순서는 주먹, 전기톱, 권총, 샷건, 슈퍼샷건, 체인건, 로켓, 플라즈마, BFG이며 끝에서 처음으로 돌아갑니다.
갖고 있지 않은 무기, 한 발 쏠 탄약이 없는 무기(BFG 40, 슈퍼샷건 2, 나머지 1), 숫자키로도 고를 수 없는 무기는 건너뜁니다.
무기 번호는 숫자키와 같은 3비트로 보내므로, DOOM II에서 슈퍼샷건을 가지고 있으면 샷건으로 갈 때 슈퍼샷건으로 바뀝니다(원본 숫자키와 같은 규칙).

예:

```c
#define DOOM_USE_VGA_SIZE
#define DOOM_AUTOMAP_NO_FOLLOW
#define DOOM_IMPLEMENTATION
#include "PureDOOM.h"
```

호출자는 `DOOM_FRAMEBUFFER_WIDTH`와 `DOOM_FRAMEBUFFER_HEIGHT`로 출력 크기를 읽을 수 있습니다. 여러 소스 파일로 빌드할 때는 PureDOOM과 호출자에 같은 컴파일 옵션을 적용합니다.

## 스코어보드

타이틀과 자동 데모 위에 반투명 스코어보드를 표시합니다. 좌우 방향키로 WAD에 있는 맵을 바꾸고, 상하 방향키로 순위를 스크롤합니다. 순위표에는 이름, 난이도, 클리어 시간, 점수를 표시합니다. 빈 맵에도 맵 번호와 **기록이 없습니다**가 표시됩니다.

싱글플레이에서 맵을 클리어하면 WAD 조합과 맵 기준으로 상위 10개 기록을 저장할 수 있습니다. 점수가 같으면 클리어 시간이 빠른 기록이 앞섭니다. 새 기록의 이름은 최대 10자이며 PC 키보드에서 `Enter`로 확정하고 `Esc`로 취소합니다.

- 처치율, 아이템 수집률, 비밀 발견률은 각각 100%당 10,000점입니다. 100%를 넘는 비율도 점수에 포함합니다. 항목별 점수의 소수점 이하는 버리며, 대상이 0개인 항목은 0점으로 계산합니다.
- 시간 점수는 맵 기준 시간(PAR)까지 남은 1ms당 1점입니다. PAR가 없는 맵은 120초를 적용하며, 상한 이상 걸리면 시간 점수는 0점입니다.
- 달성 점수와 시간 점수를 더한 뒤 **쉬움 ×0.70, 보통 ×0.85, 어려움 ×1.00, 매우 어려움 ×1.20, 악몽 ×1.50**을 적용하고 소수점 이하는 버립니다. 난이도 선택 화면에도 이 난이도 이름을 표시합니다.

점수는 `doom-<버전>-<WAD 해시>.points0`과 `doom-<버전>-<WAD 해시>.points1`에 번갈아 저장합니다. WAD 해시는 불러온 WAD의 파일명과 순서로 결정합니다. 설정 경로에 디렉터리가 있으면 그곳에 저장하며, 설정 파일명이 있으면 파일명과 점을 WAD 해시 앞에 넣습니다. 새 이름의 유효한 점수 파일이 없으면 기존 점수 경로를 확인합니다.

VGA 빌드에서 점수 기록과 세이브 이름의 한글은 UTF-16으로 저장합니다. 기존 영문 점수 파일과 세이브도 읽을 수 있습니다.

## VGA 텍스트 박스

`DOOM_USE_VGA_SIZE` 빌드에서 `doom_push_textbox()`는 현재 프레임에 표시할 널 종료 UTF-16 문자열을 복사합니다. 게임 안에서는 화면을 그리는 함수에서 호출하고, 외부 호출자는 `doom_update()` 후 프레임버퍼를 읽기 전에 호출합니다.

```c
doom_textbox_t box = { u"DOOM 한글", -4, 24, 20, 2 };
doom_push_textbox(&box);
```

`xoffset`과 `yoffset`은 화면 왼쪽 위 기준 픽셀 좌표이고, `boxwidth`와 `boxheight`는 8×16 칸 단위입니다. 위 예제의 박스는 160×32픽셀이며 왼쪽 4픽셀이 잘립니다. 반각 문자는 한 칸, 한글 등 전각 문자는 두 칸을 사용합니다. 개행이나 박스 너비에 도달하면 다음 줄로 이동하고, 마지막 줄을 넘는 내용과 화면 밖의 픽셀은 잘립니다.

`doom_get_framebuffer()`는 확대된 게임 화면에 등록 순서대로 글자 픽셀을 그립니다. 배경은 투명하며, 같은 프레임을 여러 번 읽어도 큐는 유지됩니다. 다음 게임 화면을 그리기 시작할 때 큐를 비웁니다. 화면이 녹아내리는 전환 중에는 텍스트 박스를 숨깁니다.

## 화면을 직접 내보내기

호출자가 320×200 화면과 팔레트를 직접 변환해 내보낼 때(예: 하드웨어 변환기)는 `doom_get_framebuffer()` 대신 아래 함수를 씁니다.

| 함수 | 동작 |
|---|---|
| `doom_set_screen(screen)` | 게임 화면(`SCREENWIDTH × SCREENHEIGHT` 팔레트 번호)을 호출자가 준 메모리에 둡니다. `doom_init()` 전에 부릅니다. |
| `doom_get_screen_palette()` | 지금 팔레트(256 × RGB)를 돌려줍니다. |
| `doom_draw_crosshair(draw)` | `1`이면 조준점을 게임 화면에 그리고 덮은 화소를 보관합니다. `0`이면 보관한 화소로 되돌립니다. |
| `doom_draw_text_boxes(rgb, mask, mask_stride)` | `DOOM_USE_VGA_SIZE` 빌드에서 텍스트 박스를 RGB 프레임에 그립니다. `mask`가 0이 아니면 그린 화소의 비트를 켭니다(줄 `y`가 `y × mask_stride`부터, 바이트 `b`의 비트 `i`가 화소 `8b + i`). |
| `doom_set_render_funcs(funcs)` | 기본 화질의 기둥(`R_DrawColumn`), 가로 span(`R_DrawSpan`), 화면 어둡게 하기(`V_DarkenScreen`)를 호출자 함수(예: 하드웨어 가속기)로 그립니다. `doom_init()` 전에 부릅니다. 함수가 0이 아닌 값을 돌려주면 원래 함수로 그립니다. `wait`는 겹쳐 그리는 스프라이트 앞, fuzz·번역 기둥 앞, 3D 화면 끝, 어둡게 하기 앞뒤에 부릅니다. 인자는 `DOOM.h`의 `doom_render_funcs_t` 설명을 따릅니다. |
| `doom_get_colormaps()` | colormap 표(34 × 256바이트)를 돌려줍니다. 렌더러가 쓰는 colormap은 모두 이 안에 있습니다. `doom_init()` 뒤에 부릅니다. |

글꼴은 GNU Unifont 17.0.05의 기본 다국어 평면(BMP) 비트맵입니다. 서로게이트 코드 단위는 폭과 엔딩 표시 시간에 포함하지 않고 건너뜁니다. BMP에서 글꼴에 없는 문자는 U+FFFD로 표시합니다. 글꼴 데이터의 라이선스는 [SIL Open Font License 1.1](licenses/Unifont-OFL.txt)입니다.

[BDF 원본](res/unifont-17.0.05.bdf)은 `res/`에 있습니다. PureDOOM 루트에서 `python3 tools/gen_text_font.py`를 실행하면 원본으로부터 `src/DOOM/v_font_data.c`를 생성합니다.
