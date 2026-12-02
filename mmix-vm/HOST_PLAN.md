# 호스트 연결 계획

흉내 낸 보드(`src/machine/`)를 호스트의 화면·입력·소리에 잇는다(`src/host/`). 단계마다 체크하고 커밋한다.

## 기준

- FPGA용 바이너리가 그대로 돌아야 한다(CPU_PLAN.md). 장치 레지스터는 FPGA와 같게 두고, 호스트 쪽은 FPGA 보드의 HDMI 모니터·USB 조이스틱·스피커 자리를 채운다.
- 기계(CPU와 장치)는 별도 스레드에서 돌고, 화면·입력은 주 스레드, 소리는 cpal 콜백 스레드다. 셋은 `host::Shared`(화면 버퍼, 입력 상태, 종료 요청)와 소리 이벤트 채널로만 주고받는다.
- 화면은 HDMI처럼 60 Hz마다 지금 프레임을 RAM에서 읽는다. 첫 요청 전에는 FPGA와 같은 시험 패턴이다.
- 기능(feature): `desktop`(minifb 창, 키보드, gilrs 게임패드), `audio`(cpal, opal_nrp), `kiosk`(Linux DRM/KMS 화면, evdev 입력). 기본은 `desktop`+`audio`. `--headless`는 호스트 연결 없이 지금처럼 돈다.
- 꺼짐(OFF, P 버튼 3초, 창 닫기)은 종료 코드 0, 폴트는 오류 종류 종료 코드다.

## 입력 배치

- 조이스틱 레지스터(USB STATUS·AXES·BUTTONS, drivers/PA100T-EDU/usb.c)로 넘긴다. 호스트 연결이 있으면 STATUS는 게임패드(3), VID·PID는 0079:0006이다.
- 키보드: 방향키 = 스틱, A B C D W X Y Z P M 글자 키 = 같은 이름의 버튼.
- 게임패드: 십자키·왼쪽 스틱 = 스틱, South A, East B, West C, North D, L1 W, R1 X, L2 Y, R2 Z, Start P, Select M.
- P 버튼: 3초 누르면 꺼짐, 그보다 짧게 누르고 떼면 BUTTONS의 p(뗐다 표시)를 세운다(mmix-fpga/pseudo/power/power.pseudo).

## 소리

- OPL 레지스터 쓰기는 opal_nrp(호스트 출력 샘플레이트로 생성)에 넘긴다.
- 효과음 버퍼(16비트 스테레오, MMIX 빅엔디언)는 재생 요청 때 RAM에서 읽어 순서대로 잇는다. 샘플레이트는 보간 없이 누산기로 맞춘다(mmix-fpga/pseudo/audio/mixer.pseudo).
- 효과음과 OPL을 더해 16비트로 자른다. 비프가 울리는 동안은 믹서 대신 ±0x0800 사각파다.

## 단계

- [x] 1. 연결 지점: `host::Shared`, 소리 이벤트, HDMI 60 Hz 화면 스냅샷과 시험 패턴, USB 입력 레지스터, P 버튼(뗌 표시·3초 꺼짐)
- [x] 2. 기계 스레드와 데스크톱 창(minifb, 640×480과 정수 배율), 키보드, `--headless`
- [x] 3. 게임패드(gilrs)
- [x] 4. 소리(cpal, opal_nrp, 효과음 버퍼, 비프)
- [x] 5. 키오스크(Linux): DRM/KMS 덤 버퍼 화면, evdev 키보드·게임패드

## 빌드

- 데스크톱(기본): `cargo build`. 창 배율 `--scale 1|2|4`.
- 키오스크: `cargo build --no-default-features --features kiosk,audio`, 실행은 `--kiosk`가 없어도 키오스크다(데스크톱 기능이 없으므로). DRM 장치는 `MMIX_DRM`(기본 `/dev/dri/card0`).
- `audio`는 Linux에서 ALSA(cpal)라 그 Linux에서 직접 빌드한다(Alpine은 `alsa-lib-dev`, `pkgconf`). 다른 OS에서 Linux 대상으로 교차 빌드할 때는 `audio` 없이(`--features kiosk`) 빌드된다.
- opal_nrp는 Rust 1.100 이상이 필요하다.
