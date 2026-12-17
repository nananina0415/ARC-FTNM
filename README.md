# 👻 ARC-FTNM: A RISC Computer For The New Millennium

> FPGA로 구현하는 MMIX 컴퓨터

ARC-FTNM은 MMIX를 구현하지만, 스펙을 온전히 따르지는 않습니다.

예를들어, 부동소수점 연산기 부재, 커널 주소 공간(음수) 구분 없이 앱에 하드웨어 전권 위임 등이 그러합니다.

추후에는 mmix 사양과 더 일치해지겠지만 그럼에도 의도적인 차이가 있을 수 있습니다.

따라서 MMIXware에서 동작하는 앱이 ARC-FTNM에서 동작하지 않을 수 있습니다.

## 시연 영상
<a href="https://youtu.be/xDsTvr5ZHBw"><img width="640" height="480" alt="image" src="https://github.com/user-attachments/assets/cad3671e-b24e-4a53-8dc6-eec5870064bb" /></a>


## 사양

| 항목 | 사양 |
|---|---|
| 보드 | PA100T-EDU (Xilinx Artix-7 XC7A100T) |
| CPU | MMIX 싱글 코어, 100 MHz, 한 클록에 명령 하나를 내는 순차 실행 7단 파이프라인(IF·ID·RF·PRE·EX·POST·WB) |
| 분기 예측 | 정적 예측(PB* 계열과 JMP는 분기한다고 본다) |
| 연산기 | 정수 연산만(부동소수점 없음), 정수 나눗셈기는 T-Head openc906의 `aq_iu_div` |
| 캐시 | L1 명령어 16 KB, L1 데이터 16 KB. 둘 다 직접 사상, 32바이트 라인 512개. 데이터 캐시는 write-through·no-write-allocate |
| 메모리 | DDR3 1 GB (400 MHz, AXI 256비트), 부트 ROM 64 KB |
| 화면 | HDMI 640×480 60 Hz, RGB 24비트. 320×200 8비트 팔레트 화면을 늘이는 프레임 변환기와 둠용 렌더 가속기 |
| 소리 | HDMI 오디오. OPL3 FM 음악과 효과음(11025 Hz, 16비트 스테레오)을 섞는다 |
| 입력 | USB HID 조이스틱(low-speed) |
| 저장 | SD 카드(SPI) |

## 빌드 가이드라인

### MMIX 소프트웨어 (nnix-os / apps)

MMIX 크로스 툴체인(`mmix-knuth-mmixware-gcc`, `-as`, `-ld`)과 CMake 3.15 이상이 필요하다. 툴체인은 저장소에 들어 있지 않으므로 아래 절차로 따로 만든다.

#### MMIX 툴체인 준비

binutils 2.44와 GCC 14.2.0을 `mmix-knuth-mmixware` 대상으로 빌드한다. GCC는 C 컴파일러만 만들고 libgcc는 만들지 않는다(nnix-os와 앱은 `-nostdlib`로 링크한다).

```sh
# 설치 위치. 저장소와 같은 디렉토리의 mmix-gcc에 두면 toolchain/mmix.cmake가 따로 지정하지 않아도 찾는다.
PREFIX="$(cd ARC-FTNM/.. && pwd)/mmix-gcc"
export PATH="$PREFIX/bin:$PATH"

# binutils 2.44
wget https://ftp.gnu.org/gnu/binutils/binutils-2.44.tar.xz
tar xf binutils-2.44.tar.xz
mkdir build-binutils && cd build-binutils
../binutils-2.44/configure --target=mmix-knuth-mmixware --prefix="$PREFIX" --disable-nls
make -j"$(nproc)" && make install
cd ..

# GCC 14.2.0 (C 컴파일러만)
wget https://ftp.gnu.org/gnu/gcc/gcc-14.2.0/gcc-14.2.0.tar.xz
tar xf gcc-14.2.0.tar.xz
(cd gcc-14.2.0 && ./contrib/download_prerequisites)
mkdir build-gcc && cd build-gcc
../gcc-14.2.0/configure --target=mmix-knuth-mmixware --prefix="$PREFIX" \
    --enable-languages=c --disable-nls --disable-shared --disable-threads \
    --disable-libssp --disable-libquadmath --disable-libgomp --without-headers
make -j"$(nproc)" all-gcc && make install-gcc
```

`toolchain/mmix.cmake`와 `nnix-os/rom/build.sh`는 툴체인을 다음 순서로 찾는다.

1. 환경 변수 `MMIX_TOOLCHAIN`: 도구 이름 앞부분까지의 접두어 (예: `export MMIX_TOOLCHAIN=/opt/mmix-gcc/bin/mmix-knuth-mmixware-`)
2. PATH의 `mmix-knuth-mmixware-gcc`
3. 저장소와 같은 디렉토리의 `mmix-gcc/bin`

#### 빌드

앱과 NNIX의 빌드 결과는 저장소 최상위의 `build/`에 모인다. 통합 MMIX 빌드는 `build/apps/`와 `build/nnix-os/`에, 데스크톱 앱은 `build/<앱>-desktop/` 등 앱별 경로에, 라즈베리 파이 빌드는 `build/nnix-on-pi/`에 둔다.

```sh
# 저장소 최상위에서. nnix-os(build/nnix-os/nnix.os), BIOS ROM(build/nnix-os/rom/rom.bin), 앱(build/apps/doom/doom)을 만든다.
cmake -B build -DCMAKE_TOOLCHAIN_FILE=toolchain/mmix.cmake
cmake --build build
```

640×480을 4:3이 아닌 패널에 꽉 채워 늘리는 모니터는 `-DMONITOR=<이름>`으로 정한다(`drivers/monitor-<이름>/spec.h`, 예: `dell-1708fp`). 비워 두면 4:3 화면 기준으로 빌드한다. 커널은 스펙을 C 소스에 강제 포함하고, nnix 메뉴는 `nnix-os/kernel/device/hdmi.h`의 `HDMI_LETTERBOX_*`(스펙의 `MONITOR_LETTERBOX_*`)를 뺀 영역에 그린다. 라즈베리 파이 빌드(nnix-on-pi)는 `nnix-on-pi/include/nnix_pi_monitor.h`가 정한 모니터 스펙을 쓴다.

자세한 빌드방법은 각 앱 폴더의 리드미 참고.

BIOS는 SD 카드 루트의 `nnix.os`를 부팅한다. 게임은 `/2048.app/2048.app`, `/haikyu.app/haikyu.app`처럼 SD 루트 바로 아래의 `.app` 또는 `.link.app` 폴더에 둔다. 게임 폴더 실행에는 이 규약을 지원하는 BIOS ROM, NNIX 메뉴, 앱 빌드를 사용한다.

NNIX는 SD 루트의 항목 이름만 읽어 메뉴를 만들고, 게임을 선택할 때 해당 폴더에서 `.app` 또는 `.link.app` 파일을 찾는다. 후보가 여러 개면 폴더와 이름이 같은 파일을 우선하고, 같은 순위에서는 폴더와 확장자가 같은 파일을 우선한다. 링크의 상대 실행 경로와 앱의 상대 파일 경로는 실행 항목이 있는 폴더를 기준으로 한다. 루트에 직접 둔 실행 파일과 링크 파일도 메뉴에서 실행할 수 있다.

### FPGA (mmix-fpga)

CPU와 주변장치는 회로 의사코드(`mmix-fpga/pseudo/`)로 작성하고, 변환기(`mmix-fpga/crosscompiler/`)가 Verilog로 바꾼다.

Python 3.10 이상과 Xilinx Vivado가 필요하다. Vivado는 PATH, `/opt/Xilinx`, `/tools/Xilinx` 순으로 찾는다. `system` 대상은 부트 ROM을 만들기 때문에 위의 MMIX 툴체인과 CMake도 필요하다.

외부 RTL은 git 서브모듈이므로 먼저 받아 둔다.

```sh
git submodule update --init \
    mmix-fpga/third_party/hdl-util_hdmi mmix-fpga/third_party/gtaylormb_opl3_fpga \
    mmix-fpga/third_party/m1nl_usb_hid_host mmix-fpga/third_party/T-head-Semi_openc906
```

```sh
mmix-fpga/build.sh [보드명] [cpu|system] [--rebuild-rom]
```

- `cpu`(기본값): CPU Verilog(`mmix-fpga/src/cpu/`)를 만들고 out-of-context 합성한다. 사용량·타이밍 보고서는 `build/mmix-fpga/synth/`에 나온다.
- `system`: 보드 최상위 System(CPU·MIG·SD·HDMI·OPL3·믹서·부트 ROM)의 Verilog(`mmix-fpga/src/system/`)를 만들고 MIG IP 생성, 합성, 배치, 배선, 비트스트림까지 진행한다. 결과는 `build/mmix-fpga/system/system.bit`와 보고서다.
- `system`은 `build/rom/<보드>/rom.bin`을 사용한다. 없을 때 `nnix-os/rom/build.sh`로 만들고, `--rebuild-rom`을 지정하면 다시 빌드한다.

보드 업로드 단계는 없다. CPU 설계와 검증 도구는 `mmix-fpga/README.md`, `mmix-fpga/AGENTS.md`, `mmix-fpga/test/cpu/README.md` 참고.

`board/` 아래에 보드가 하나뿐이면 보드명 생략 가능. 앞부분만 입력해도 유일하게 특정되면 자동 선택된다.

보드별 설정은 `mmix-fpga/board/<보드명>/` 안에서만 관리한다:
- `board.tcl` — 파트번호, JTAG 장치명, XDC 경로
- `pins.xdc` — 핀 배치, 타이밍, 비트스트림 설정
- `mig.prj` — DDR3 MIG IP 설정

### 가상 머신 (mmix-vm)

FPGA용 바이너리(BIOS ROM, nnix.os, 앱)를 PC와 라즈베리파이에서 그대로 실행하는 Rust VM이다. Rust 1.100 이상이 필요하다.

```sh
cd mmix-vm
cargo build --release
../build/mmix-vm/release/mmix-vm --rom ../build/nnix-os/rom/rom.bin --sd <SD 카드 이미지>
```

흉내 낼 보드는 `MMIX_BOARD`로 고른다(실제 보드가 하나면 자동). 기능 선택(데스크톱 창, 소리, Linux 키오스크), 실행 인자, 입력 배치, 종료 코드는 `mmix-vm/README.md` 참고.


## 디렉터리 구조

```
ARC-FTNM/
├── CMakeLists.txt                 — MMIX 소프트웨어 통합 빌드 (nnix-os·BIOS ROM·앱)
├── toolchain/mmix.cmake           — MMIX 크로스 컴파일 툴체인 (MMIX_TOOLCHAIN, PATH, 저장소 옆 mmix-gcc/bin 순으로 찾음)
├── tools/
│   ├── gen_license_notice.py      — 빌드 단위별 NOTICE 파일 자동 생성
│   └── mkexe.py                   — ELF를 nnix 실행파일(헤더 + 이미지 + 레지스터 영역)로 변환
├── apps/                          — 앱별 README.md에 빌드·실행 방법
│   ├── 2048/                      — 2048 (원본 2048.c MIT)
│   ├── catjump/                   — 골목 질주 (Chromium 공룡 게임 기준, BSD 3-Clause)
│   ├── tetris/                    — 테트리스
│   ├── rogue/                     — Rogue 포트 (modern-rogue-kr: Git subtree, Rogue 라이선스)
│   ├── haikyu/                    — 하이큐 배구 포트
│   ├── cdogs/                     — C-Dogs SDL 포트 (cdogs-sdl-kr: 별도 저장소, GPL v2)
│   ├── taisei/                    — 타이세이 포트 (taisei-kr: 별도 저장소, MIT)
│   └── doom/                      — DOOM 포팅 (GPL v2)
│       ├── src/
│       │   ├── main.c             — FPGA 빌드 진입점 (입력·오디오·음악·비디오 루프)
│       │   ├── patch_puredoom.h   — MMIX 빅엔디언 버그 패치
│       │   ├── test_on_sim.c      — 시뮬레이터 빌드 진입점
│       │   └── test_stdio.c       — libc stdio 검증 테스트
│       ├── freedoom-0.13.0/       — Freedoom WAD 데이터 (BSD 3-Clause)
│       ├── gen_puredoom_h.py      — PureDOOM.h 패치 생성 스크립트
│       ├── check-fp.sh            — 부동소수점 명령어 검출 스크립트
│       ├── notice-map.json        — 라이선스 고지 매핑
│       ├── link.ld                — ELF 링커 스크립트 (tools/mkexe.py로 실행파일 변환)
│       ├── PureDOOM_kr.md         — 원본 PureDOOM 리드미 한국어 번역
│       └── PureDOOM/              — PureDOOM-Global (원본 Daivuk/PureDOOM, Git subtree, GPL v2)
│           ├── res/unifont-17.0.05.bdf — VGA 텍스트 박스용 GNU Unifont (SIL OFL v1.1)
│           └── thirdparty/SDL/    — 데스크톱 예제용 SDL3 (Git 서브모듈)
├── drivers/
│   ├── fpga/                      — FPGA 공통 드라이버 (보드 독립)
│   │   ├── audio.c                — OPL3·오디오 믹서 MMIO
│   │   └── memmap.c               — FPGA MMIO 맵 테이블
│   ├── PA100T-EDU/                — PA100T-EDU 보드 전용 드라이버
│   │   ├── board.ld               — 보드 상수 (BIOS ROM 링크용)
│   │   ├── memmap.c               — 보드 MMIO 맵 테이블
│   │   ├── video.c                — HDMI·LCD 프레임버퍼 출력
│   │   ├── sd_card.h/c            — SD 카드 SPI 인터페이스
│   │   ├── usb.c                  — USB HID 조이스틱
│   │   └── timer.c                — 하드웨어 타이머 (블록 34 MICROS, 부팅 이후 µs)
│   ├── usb-joystick-arc-968/      — USB 조이스틱(0079:0006) 입력 리포트 측정 기록
│   ├── vm/board.ld                — VM용 BIOS ROM 보드 상수 (VIRTUAL_BOARD: 실제 보드 아님)
│   ├── monitor.cmake              — 모니터 선택 (-DMONITOR=<이름>)
│   └── monitor-dell-1708fp/       — Dell 1708FP 스펙 (640×480을 5:4 패널에 늘림, 4:3 레터박스 네 값)
├── mmix-vm/                       — FPGA 바이너리를 그대로 실행하는 Rust 가상 머신 (README.md)
│   ├── src/cpu/                   — MMIX 전체 명령 집합 해석기 (CPU_PLAN.md)
│   ├── src/machine/               — 흉내 내는 보드의 RAM·MMIO 장치 (DEVICE_PLAN.md)
│   ├── src/host/                  — 화면·입력·소리 연결 (HOST_PLAN.md)
│   ├── src/bin/mmo.rs             — MMIXware mmix와 결과를 맞춰 보는 .mmo 실행기
│   ├── notice-map.json            — 라이선스 고지 매핑
│   └── licenses/                  — 외부 크레이트(MIT) 라이선스 전문
├── mmix-fpga/                     — FPGA 컴퓨터 (회로 의사코드 → Verilog)
│   ├── README.md                  — 시스템 구성, MMIO 맵, 부트, DMA, 오디오
│   ├── build.sh                   — 빌드 자동화 (crosscompiler → 부트 ROM → Vivado)
│   ├── build.tcl                  — Vivado 스크립트 (cpu: out-of-context 합성, system: MIG·합성·배치·배선·비트스트림)
│   ├── board/                     — 빌드에 필요한 보드와 칩에 종속적인 설정들
│   │   └── PA100T-EDU/
│   │       ├── board.tcl          — 보드 종속 설정 (파트번호, JTAG 장치명, XDC 경로)
│   │       ├── pins.xdc           — 핀 배치 제약
│   │       └── mig.prj            — DDR3 MIG IP 설정
│   ├── constraints/system.xdc     — 보드 독립 타이밍 제약 (비동기 클럭 그룹)
│   ├── pa_edu_ddr3_mig.xdc        — DDR3 MIG 핀 배치
│   ├── pseudo/                    — CPU·주변장치 회로 의사코드 (문법: pseudo/grammar.md)
│   ├── crosscompiler/             — 의사코드 → Verilog 변환기
│   ├── src/cpu/                   — 생성된 CPU Verilog (sources.f)
│   ├── src/rom/                   — BIOS 동작 메모 (ROM 코드는 nnix-os/rom/)
│   ├── tools/bin2mem.py           — rom.bin을 부트 ROM 초기값($readmemh)으로 변환
│   ├── verification/              — 생성 RTL 검증과 명령어별 회귀 테스트 실행기
│   ├── test/cpu/                  — 명령어별 MMIXAL 프로그램과 기대값
│   ├── docs/                      — 분석 보고서와 타이밍 클로저 기록
│   ├── op체크리스트.md            — MMIX 명령어 구현 체크리스트
│   ├── 구현범위 / 할것            — 구현 범위와 할 일 메모
│   ├── mmix-doc.pdf               — MMIX 사양 문서
│   └── third_party/               — git 서브모듈
│       ├── gtaylormb_opl3_fpga/   — OPL3 FM 합성기 RTL (LGPL v3)
│       ├── hdl-util_hdmi/         — HDMI 인코더 RTL (MIT / Apache-2.0)
│       ├── m1nl_usb_hid_host/     — USB HID 호스트 RTL, FS+LS (Apache-2.0)
│       └── T-head-Semi_openc906/  — 정수 나눗셈기 RTL aq_iu_div (Apache-2.0)
├── nnix-on-pi/                    — 라즈베리 파이에서 nnix 메뉴와 앱을 네이티브로 실행 (README.md)
│   ├── setup-tools.sh             — 크로스 빌드 도구 설치 (Rust, zig, cargo-zigbuild, Alpine sysroot)
│   ├── build.sh                   — 런타임·메뉴·앱·cdogs·타이세이 크로스 빌드
│   ├── runtime/                   — 커널 API·드라이버 함수를 제공하는 런타임 (Rust)
│   ├── include/                   — 파이용 헤더 (모니터 스펙 nnix_pi_monitor.h, 런타임 확장 함수)
│   └── cmake/                     — 런타임 타깃과 aarch64 툴체인
└── nnix-os/
    ├── CMakeLists.txt             — nnix.os·BIOS ROM 빌드
    ├── link.ld                    — 로우 바이너리 링커 스크립트
    ├── notice-map.json            — 라이선스 고지 매핑
    ├── res/
    │   └── unifont-17.0.05.bdf    — GNU Unifont (SIL OFL v1.1)
    ├── tools/
    │   └── gen_font.py            — unifont.h 빌드 타임 생성 스크립트
    ├── rom/                       — BIOS ROM (MMIX 어셈블리, MMIO 블록 0~15에 올라감)
    │   ├── CMakeLists.txt         — rom.bin 빌드 (nnix_rom 타깃)
    │   ├── build.sh               — ROM만 따로 빌드 (mmix-fpga/build.sh가 호출)
    │   ├── rom.ld / rom.inc       — 링커 스크립트, 공용 상수
    │   ├── main.s                 — 진입점 (ROM 주소로 이동 후 부트 플래그 해제)
    │   ├── boot.s / loader.s      — OS 실행파일 탐색, 실행파일 적재와 레지스터 복원
    │   ├── sd.s / fat.s           — SD 카드 SPI, FAT32 읽기
    │   └── test/                  — 시뮬레이터용 ROM 테스트 (run_rom_test.py)
    ├── libc/                      — 앱이 링크하는 C 런타임 API
    │   ├── crt0.s                 — 공통 스타트업 (BSS 초기화·스택 설정·main 호출)
    │   ├── args.c                 — argc/argv 초기화 (_args_init)
    │   ├── stdio.h/c
    │   ├── stdlib.h/c
    │   ├── string.h/c
    │   ├── unistd.h/c
    │   ├── alloca.h
    │   ├── _print.h/c             — 포맷 이터레이터 (printf 내부)
    │   └── sys/time.h
    ├── kernel/                    — 커널 정적 라이브러리 (OS와 앱이 함께 링크)
    │   ├── kernel.cmake           — 라이브러리 정의 (FatFs·보드 드라이버 포함)
    │   ├── sys.h/c                — 커널 API (파일·앱 실행·장치·MIDI). 앱이 직접 호출
    │   ├── syscall.h              — 함수 번호 (시뮬레이터 TRAP과 주석의 옛 TRAP 규약)
    │   ├── midi.h/c               — MIDI → OPL3 신디사이저 (GENMIDI 악기)
    │   ├── device/                — 장치 인터페이스 헤더
    │   │   ├── types.h            — MMIO 맵 구조체·장치 열거형
    │   │   ├── audio.h            — PCM 오디오 믹서
    │   │   ├── opl.h              — OPL3 FM 합성기
    │   │   ├── hdmi.h / lcd.h     — 비디오 출력
    │   │   ├── usb.h              — USB HID (joystick_t)
    │   │   ├── timer.h            — 하드웨어 타이머
    │   │   ├── uart.h             — UART 시리얼
    │   │   ├── spi.h / i2c.h      — SPI·I2C 버스
    │   │   ├── gpio.h             — 범용 GPIO
    │   │   ├── eth.h              — 이더넷
    │   │   ├── qspi.h             — QSPI 플래시
    │   │   ├── seg7.h             — 7세그먼트 디스플레이
    │   │   └── bios_rom.h         — BIOS ROM 접근
    │   ├── fs.h/c                 — 파일시스템, 파일 핸들 관리
    │   ├── diskio.c               — FatFs ↔ SD 카드
    │   ├── mem.h/c                — 메모리 배치(힙·두 스택)와 힙 관리
    │   └── proc.h/c               — 앱 실행 ($255=exe클러스터, $254=링크클러스터)
    ├── src/
    │   ├── crt1.s                 — OS 스타트업 (_start 호출)
    │   ├── trap.s.bak / trap.c.bak — 상주 OS용 트랩 핸들러. 빌드하지 않음
    │   └── main.c                 — 부팅 메뉴 TUI
    └── third_party/
        └── fatfs/                 — FatFs (1-clause BSD)
```

## 🤝 Contributing & Licensing Policy ⚖️

아크팬텀(ARC-FTNM)은 오픈 소스 기여를 통해 완성됩니다. 

MMIX CPU 구현부터 주변장치, 시스템 소프트웨어, UI 디자인, 앱 포팅, 문서화, 테스팅, 아이디어 제시까지 모든 분야의 기여를 환영합니다.

- **어떻게 시작하나요?** [전체 기여 가이드라인 읽어보기](./CONTRIBUTING.md)

- **개발 환경 설정:** 각 리포지토리의 `README.md`를 참고해 주세요.

### **라이선스**
  - ARC-FTNM의 모든 코드는 생태계의 유연성과 보안을 위해 기본적으로 **듀얼 라이선스(Dual License)** 정책을 채택하고 있습니다. 여러분의 모든 기여는 Apache 2.0 및 MIT 듀얼 라이선스 하에 관리됩니다.
  - 별도의 명시가 없는 한, 이 저장소의 모든 리포지토리에 대한 기여는 위 두 라이선스 조건에 동의한 것으로 간주됩니다.

#### **법적 합의 (중요)**: 아크팬텀 프로젝트에 기여함으로써, 귀하는 다음 사항에 동의하게 됩니다:
  1. 귀하의 기여물은 프로젝트가 채택한 **Apache License 2.0** 및 **MIT License** 하에 듀얼 라이선스로 공개됩니다.
  2. 귀하는 본인의 기여물에 대해 Apache License 2.0에 명시된 **특허 허여(Patent Grant)** 조항을 준수하며, 사용자들에게 관련 특허 권한을 부여하는 것에 동의합니다.

  이러한 조항은 프로젝트의 무결성을 유지하고 모든 사용자와 기여자를 법적으로 보호하기 위함입니다.

  **라이선스 예외 컴포넌트**

  아래 경로의 코드는 해당 컴포넌트 고유의 라이선스를 따르며, 기본 듀얼 라이선스가 적용되지 않습니다.

  ```
  ARC-FTNM/
  ├── apps/
  │   ├── doom/                         — GPL v2  (PureDOOM-Global와 결합)
  │   │   ├── PureDOOM/                 — GPL v2  (Daivuk/PureDOOM의 PureDOOM-Global 포크)
  │   │   │   ├── res/unifont-17.0.05.bdf — SIL OFL v1.1  (VGA 텍스트 박스 글꼴)
  │   │   │   ├── src/DOOM/v_font_data.c  — SIL OFL v1.1  (Unifont 비트맵 데이터)
  │   │   │   └── thirdparty/SDL/        — Zlib  (데스크톱 예제용 SDL3)
  │   │   └── freedoom-0.13.0/          — BSD 3-Clause  (외부 리소스)
  │   ├── 2048/LICENSE-2048             — MIT  (원본 2048.c)
  │   ├── catjump/Chromium-LICENSE.txt  — BSD 3-Clause  (Chromium 공룡 게임)
  │   ├── cdogs/cdogs-sdl-kr/           — GPL v2  (별도 저장소)
  │   ├── taisei/taisei-kr/             — MIT, 음악 CC-BY 4.0  (별도 저장소)
  │   └── rogue/modern-rogue-kr/        — Rogue 라이선스 (LICENSE.TXT, BSD 형식)
  │       └── res/unifont_upper-17.0.05.hex — SIL OFL v1.1 (BMP 밖 기호용 GNU Unifont Upper)
  ├── mmix-fpga/
  │   └── third_party/
  │       ├── gtaylormb_opl3_fpga/      — LGPL v3  (외부 라이브러리)
  │       ├── hdl-util_hdmi/            — MIT / Apache-2.0  (외부 라이브러리)
  │       ├── m1nl_usb_hid_host/        — Apache-2.0  (외부 라이브러리)
  │       └── T-head-Semi_openc906/     — Apache-2.0  (외부 라이브러리)
  ├── mmix-vm/
  │   └── licenses/                     — 외부 크레이트 라이선스 전문 (opal_nrp MIT, drm MIT)
  └── nnix-os/
      ├── res/
      │   └── unifont-17.0.05.bdf       — SIL OFL v1.1  (외부 리소스)
      └── third_party/
          └── fatfs/                    — 1-clause BSD  (외부 라이브러리)
  ```

  각 디렉토리 내 `LICENSE` 파일을 참조하세요.

  **고지 (LGPL v3 — gtaylormb/opl3_fpga)**

  이 프로젝트의 FPGA 비트스트림은 [gtaylormb/opl3_fpga](https://github.com/gtaylormb/opl3_fpga)를 포함합니다.
  해당 라이브러리는 GNU Lesser General Public License v3 (LGPL-3.0)의 적용을 받습니다.
  라이선스 전문은 `mmix-fpga/third_party/gtaylormb_opl3_fpga/COPYING.LESSER`를 참조하세요.
  LGPL-3.0에 따라 소스 코드 접근 및 수정된 라이브러리로의 재합성이 가능해야 합니다.
  해당 라이브러리는 git 서브모듈(`mmix-fpga/third_party/gtaylormb_opl3_fpga/`)로 참조되며,
  원본 소스는 https://github.com/gtaylormb/opl3_fpga 에서 제공됩니다.
