# C-Dogs SDL 포트

[C-Dogs SDL](https://github.com/cxong/cdogs-sdl)을 Windows, NNIX(FPGA), NNIX on PI(라즈베리 파이)에서 실행하는 포트입니다. 게임 소스는 포크 [cdogs-sdl-kr](https://github.com/nananina0415/cdogs-sdl-kr)(`cdogs-sdl-kr/`, 별도 저장소)이고, 이 폴더에는 빌드 스크립트와 NNIX 연결 코드가 있습니다. 조작은 [CONTROLS.md](CONTROLS.md)에 있습니다.

ARC-FTNM 저장소 루트에서 실행합니다.

| 대상 | 명령 | 결과 |
| --- | --- | --- |
| Windows | `python apps/cdogs/run.py` | `build/cdogs-windows/src/cdogs-sdl.exe` |
| NNIX(FPGA) | `python apps/cdogs/build_mmix.py` | `build/cdogs-fpga/sd/` |
| 파이 | `nnix-on-pi/build.sh`가 `build_pi.py`를 부른다 | nnix-on-pi 빌드 폴더의 `cdogs/sd/cdogs.app/` |

- `run.py`는 MinGW-w64로 빌드하고 실행합니다. `--build-only`는 빌드만 하고, `--profile`은 화면 전환과 느린 프레임을 로그에 남깁니다.
- `build_mmix.py`는 Newlib이 있는 MMIX GCC(`--compiler`)와 호스트 protoc(`--protoc`)으로 빌드합니다. SDL2·SDL2_mixer·libxmp-lite 소스는 빌드 폴더(`build/cdogs-mmix-deps/`)에 받습니다.
- `build_pi.py`는 MMIX 빌드와 같은 SDL 구성으로, 파이의 musl과 nnix-on-pi 런타임에 링크합니다. 결과 폴더에는 `cdogs.app`, 게임 데이터(`data`, `dogfights`, `graphics`, `missions`, `music`, `sounds`), `COPYING`이 들어 있으며 SD의 `/cdogs.app/`에 둡니다.
- 설정 파일이 없을 때의 언어는 한국어입니다(설정 → 언어에서 바꿉니다).

## 구성

| 경로 | 내용 |
| --- | --- |
| `port/nnix_sdl_deps.cmake` | NNIX 대상(MMIX, 파이) 공통 SDL2·SDL2_mixer·libxmp-lite 구성. SDL은 dummy 비디오에 NNIX 백엔드를 붙인다 |
| `port/nnix_backend.c` | NNIX 화면(모니터 레터박스 안에 그림)·입력 |
| `port/nnix_sdl.c` | NNIX 소리·시간 |
| `port/nnix_input.c`, `port/panel_buttons.h` | 패널 입력 매핑 |
| `port/controls.*`, `port/controls.patch`, `port/prepare_controls.py` | 패널 조작용으로 게임 소스(메뉴·게임 루프 등)를 빌드할 때 고쳐 쓰는 패치와 적용 스크립트, 조작 정의 |
| `port/nnix_posix.c`, `port/posix/` | MMIX 빌드의 POSIX 파일·디렉터리 함수와 시작 코드 |
| `port/mmix_game.cmake`, `port/pi_game.cmake` | MMIX·파이 빌드 설정 |
| `port/pi_main.c` | 파이 실행 파일의 시작 코드(게임 폴더에서 에셋과 설정을 연다) |

## 라이선스

C-Dogs SDL은 GPL v2입니다(`cdogs-sdl-kr/COPYING`). SD 폴더에는 `COPYING`을 함께 둡니다.
