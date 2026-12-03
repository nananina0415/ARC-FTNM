# mmix-vm

FPGA용으로 빌드한 ARC-FTNM 바이너리(BIOS ROM, nnix-os, 앱)를 PC와 라즈베리파이에서 그대로 실행하는 MMIX 가상 머신이다.

FPGA용 바이너리는 VM에서 반드시 돌아야 한다. VM은 FPGA보다 많은 명령과 동작(부동소수점, RESUME, trip 핸들러 등)을 지원하며, VM용 앱이 FPGA에서 돌지 않는 것은 괜찮다. 특권 모드와 가상 주소 변환은 없다.

## 구성

| 경로 | 내용 | 계획·기준 |
|---|---|---|
| `src/cpu/` | MMIX 전체 명령 집합 해석기. 부동소수점은 x86-64·AArch64 `asm!` | `CPU_PLAN.md` |
| `src/machine/` | 흉내 내는 보드: RAM, MMIO 디코더, 부트 ROM, 시스템 제어, 타이머, 콘솔, SD, 프레임 변환기, 렌더 가속기, HDMI, OPL·믹서, USB | `DEVICE_PLAN.md` |
| `src/host/` | 호스트 연결: 데스크톱 창·키보드·게임패드, Linux 키오스크 화면·입력, 소리 | `HOST_PLAN.md` |
| `src/bin/mmo.rs` | mmixal `.mmo`를 mmix-sim 규칙으로 실행해 MMIXware `mmix`와 결과를 맞춰 보는 도구 | `CPU_PLAN.md` |
| `build.rs` | 흉내 낼 보드를 골라 RAM 크기와 장치 맵을 정한다 | |

## 보드

흉내 낼 보드는 빌드할 때 환경 변수 `MMIX_BOARD`로 고른다. 후보는 `drivers/*/board.ld`가 있고 `VIRTUAL_BOARD`가 0이 아닌 폴더(`drivers/vm` 등)를 뺀 실제 보드이며, 하나뿐이면 자동으로 고른다(지금은 PA100T-EDU).

RAM 크기는 그 보드 `board.ld`의 `MEM_SIZE`이고, 쓴 64 KB 단위만 호스트 메모리를 잡는다. 장치 주소와 레지스터 동작은 FPGA 의사코드(`mmix-fpga/pseudo/`)를 따르며, SD 전송·프레임 변환 같은 처리 시간은 즉시 끝나는 것으로 둔다.

## 빌드

Rust 1.100 이상이 필요하다(opal_nrp).

| 기능(feature) | 내용 | 기본 |
|---|---|---|
| `desktop` | 창(minifb), 키보드, 게임패드(gilrs) | 켜짐 |
| `audio` | 소리 출력(cpal), OPL3 합성(opal_nrp) | 켜짐 |
| `kiosk` | Linux DRM/KMS 화면(drm), 키보드·게임패드(evdev) | 꺼짐 |

```sh
cargo build --release                                            # 데스크톱
cargo build --release --no-default-features --features kiosk,audio # 라즈베리파이 키오스크
cargo build --release --no-default-features                      # 화면 없이(--headless)만
```

빌드 결과는 `.cargo/config.toml`에 따라 저장소의 `build/mmix-vm/`에 둔다. aarch64 musl 대상은 `rust-lld`로 링크한다.

`audio`는 Linux에서 ALSA를 쓰므로 그 Linux에서 직접 빌드한다(Alpine은 `alsa-lib-dev`, `pkgconf`). 다른 OS에서 Linux 대상으로 교차 빌드할 때는 `audio` 없이 빌드된다.

## 실행

```sh
mmix-vm --rom <rom.bin> [--sd <디스크 이미지>] [--max 명령수] [--ppm <파일>] [--headless] [--kiosk] [--scale 1|2|4]
```

| 인자 | 뜻 |
|---|---|
| `--rom` | BIOS ROM 이미지(`nnix-os/build/rom/rom.bin`, 64 KB 이하) |
| `--sd` | SD 카드 디스크 이미지(FAT32, 읽고 쓴다). 없으면 카드 없음 |
| `--max` | 이만큼 명령을 실행하면 멈춘다 |
| `--ppm` | 끝날 때 화면(640×480)을 PPM 파일로 저장한다 |
| `--headless` | 창·입력·소리 없이 돈다. 콘솔은 표준 출력이다 |
| `--kiosk` | 창 대신 DRM/KMS 화면과 evdev 입력. 장치는 `MMIX_DRM`(기본 `/dev/dri/card0`) |
| `--scale` | 데스크톱 창 배율 |

화면은 60 Hz마다 HDMI가 가리키는 프레임을 읽어 내고, 첫 화면 요청 전에는 FPGA와 같은 시험 패턴이다. 소리 장치나 게임패드를 쓸 수 없으면 그것 없이 돈다.

### 입력

조이스틱 레지스터에는 USB 조이스틱 0079:0006이 꽂힌 것처럼 보인다.

| 입력 | 스틱 | a b c d w x y z | p m |
|---|---|---|---|
| 키보드 | 방향키 | 같은 이름의 글자 키 | P, M |
| 게임패드 | 십자키·왼쪽 스틱 | South East West North L1 R1 L2 R2 | Start, Select |
| 키오스크의 0079:0006 | 스틱 | `drivers/usb-joystick-arc-968/README.md` 배치 | 같은 배치 |

P를 3초 누르면 꺼지고, 짧게 눌렀다 떼면 FPGA처럼 p(뗐다 표시)가 선다. 데스크톱 창을 닫아도 꺼진다.

### 종료 코드

| 코드 | 뜻 |
|---|---|
| 0 | 꺼짐(OFF, P 3초, 창 닫기), HALT, `--max` 도달 |
| 1~5 | 폴트. FPGA 오류 코드의 종류(1 CPU, 2 보드, 3 BIOS, 4 커널, 5 알 수 없음) |
| 64 | 인자·파일 오류 |

폴트의 16비트 오류 코드와 뜻, 문제 명령의 어셈블리, 주소와 주요 레지스터는 표준 오류로 낸다.

## MMIXware와 맞춰 보기

```sh
mmixal prog.mms
mmix prog.mmo > sim.txt
cargo run --bin mmo -- prog.mmo > vm.txt   # --trace: 실행한 명령을 표준 오류로
```

`mmo`는 mmix-sim과 같은 규칙(postamble, Pool_Segment 인자, `UNSAVE $255`로 시작)으로 적재하고, 시스템 호출은 Halt·Fputs·Fwrite(StdOut·StdErr)만 흉내 낸다.

## 라이선스

mmix-vm 코드는 저장소 기본 라이선스(Apache-2.0 / MIT)를 따른다. 외부 크레이트의 고지는 `notice-map.json`(직접 의존 크레이트)에 두고 `tools/gen_license_notice.py`로 NOTICE를 만든다. MIT 크레이트의 라이선스 전문은 `licenses/`에 있다.
