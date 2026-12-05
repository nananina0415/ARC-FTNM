# mmix-fpga

MMIX CPU와 주변장치를 PA100T-EDU(xc7a100t) 보드에 올리는 FPGA 설계다.
CPU 설계는 `pseudo/cpu/`, 진행 기록은 `할것`, 지원 범위는 `구현범위`에 있다.

## System

`System`(`pseudo/system/system.pseudo`)은 CPU와 주변장치를 묶는 최상위 모듈이다.
지금은 CPU, DMA 모듈, AXI·MMIO 타임아웃과 주소 디코더, 부트 ROM, 시스템 제어, SD, HDMI, 프레임 변환기, 렌더 가속기, OPL3, 오디오 믹서, USB HID, 타이머, 전원 회로를 배치했다.
`PixelClock`(ui_clk에서 MMCM 하나)이 HDMI 화소 클럭(25.2 MHz, 126 MHz)과 OPL3 클럭(12.727 MHz)을 함께 만든다.
바깥 포트는 `pin`으로 선언해 `pins.xdc`·MIG 제약이 찾는 이름(`sys_clk_p`, `sys_rstn`, `ddr3_*`, `sd_*`, `hdmi_*`)으로 나온다.

## 장치 레지스터(MMIO)

CPU는 주소 [2^48, 2^49)의 접근을 `mmio` 포트(`pseudo/mmio/mmio.pseudo`)로 낸다.
장치 주소는 `(1<<48) | (블록<<12)`이다(nnix-os `kernel/device/types.h`의 `mmio_base`).
`MmioDecoder`(`pseudo/system/mmio_decoder.pseudo`)가 블록 번호로 나누고, 장치가 없는 블록은 오류로 응답한다. CPU와 디코더 사이의 `MmioTimeout`(`pseudo/system/mmio_timeout.pseudo`)은 2^16 - 1 클록 안에 ack가 없으면 오류로 응답하고 타임아웃을 표시한다. RAM 쪽도 CPU AXI와 Dma 사이의 `AxiTimeout`(`pseudo/system/axi_timeout.pseudo`)이 2^16 - 1 클록 동안 어느 채널에서도 핸드셰이크가 없으면 SLVERR로 응답하고 타임아웃을 표시한다. 두 회로 모두 타임아웃 뒤에는 리셋까지 모든 요청에 바로 오류로 응답한다(아래 "전원과 폴트").

| 블록 | 장치 | 모듈 |
|---|---|---|
| 0~15 | 부트 ROM (64KB) | `boot::BootRomDevice` |
| 16 | 콘솔 (커널 표준 출력. octa 쓰기의 하위 8비트) | 디버그 빌드: `debug::JtagDebug`, 그 밖: 받아서 버림 |
| 17 | SD (SPI) | `sd::SdSpi` |
| 24~27 | HDMI | `hdmi::HdmiOut` |
| 34 | 타이머 (0x00 MICROS: 리셋 이후 µs, 읽기 전용) | `timer::Timer` |
| 35 | USB HID | `usb::UsbHid` |
| 0xFFFF | OPL3 | `audio::OplDevice` |
| 0xFFFE | 오디오 믹서 | `audio::Mixer` |
| 0xFFFD | 시스템 제어 (0x00 boot, 0x08 FAULT, 0x10 OFF, 0x18 BEEP) | `boot::SysControl` |
| 0xFFFC | 렌더 가속기 (status, colormap, 기둥·바닥·천장·어둡게 하기 명령) | `render::RenderAccel` |
| 0xFF80~0xFFBF | 프레임 변환기 (원본 창 0xFF80~0xFF8F, 레지스터 0xFF90, 글자 마스크 창 0xFFA0~0xFFAF) | `frame::FrameConvert` |

CPU의 MMIO 경로는 모든 크기의 load와 store를 받고, 명령어 페치도 MMIO를 읽는다(캐시 없음). store는 바꿀 바이트를 `write_mask`로 함께 보낸다. 부분 store(octa가 아닌 store)는 프레임 변환기만 받고, 다른 장치로 가는 부분 store는 `MmioDecoder`가 장치에 보내지 않고 오류로 응답한다.

## 부트

설계 제약: MMIO 오프셋 0(블록 0~15)은 부트 ROM이다.

- reset 뒤 시스템 제어의 boot=1이다. 이때 CPU는 [0, 2^16)을 같은 오프셋의 MMIO로 보내므로, reset 벡터 0에서 부트 ROM의 첫 명령을 실행한다.
- ROM(`nnix-os/rom`, `rom.ld`로 2^48에 링크)의 진입 코드는 2^48 쪽 주소로 GO한 뒤 boot에 0을 써서 [0, 2^16)을 RAM으로 돌린다. 이후 ROM은 2^48 쪽에서 실행된다.
- ROM 내용은 비트스트림에 들어간다. `build.sh ... system`은 저장소의 `build/rom/<보드>/rom.bin`이 없을 때 `nnix-os/rom/build.sh`로 만들고, `--rebuild-rom`을 지정하면 다시 빌드한다. `tools/bin2mem.py`가 octa 단위 `$readmemh` 파일(`build/mmix-fpga/rom/boot_rom.mem`)로 바꿔 합성에 넘긴다.
- ROM 빌드에는 CMake와 MMIX 툴체인이 필요하다. `nnix-os/rom/build.sh`는 `nnix-os/rom/CMakeLists.txt`를 `toolchain/mmix.cmake`로 빌드하며, 툴체인은 `MMIX_TOOLCHAIN` 환경 변수, PATH, 저장소와 같은 디렉토리의 `mmix-gcc/bin` 순으로 찾는다.

블록 번호는 `drivers/PA100T-EDU/memmap.c`와 `drivers/fpga/memmap.c`, 레지스터 배치는 각 드라이버(`sd_card.c`, `video.c`, `audio.c`, `timer.c`)를 따른다.

- SD: SPI mode 0. `sd_clk`, `sd_cmd`(MOSI), `sd_data0`(MISO), `sd_data3`(CS)만 쓴다.
  SPI 클럭은 ui_clk 100 MHz 기준이다. 드라이버 주석은 60 MHz 기준이라 CLKDIV 74는 약 333 kHz, 1은 25 MHz가 된다.
- HDMI: 640×480 60 Hz 고정, 화소 클럭 25.2 MHz(ui_clk에서 MMCM). 프레임은 DDR의 RGB 24비트를
  `stride × height` 바이트만큼 이어서 읽는다. ctrl 요청과 프레임 변환기의 전환 요청은 다음 수직 공백에 반영한다. 첫 요청 전과 폴트 동안에는 640×480·4:3 확인용 시험 패턴(32화소 바둑판, 가장자리 색 선, 가운데 십자선)을 낸다. 오디오는 믹서 출력을 함께 보낸다(아래 "오디오").
- 프레임 변환기: 아래 "프레임 변환기".

빌드: `build.sh [보드명] system`. crosscompiler로 `src/system/`을 만들고 Vivado로
비트스트림과 합성·배치·배선 보고서를 저장소의 `build/mmix-fpga/system/`에 낸다. MIG IP는 `build/mmix-fpga/ip/`에 두고,
Vivado 버전·부품·`mig.prj` 내용이 같으면 생성과 IP 합성을 건너뛴다. 대상을 빼면 CPU 단독 합성(`cpu`)이다.
설계 제약(클럭 도메인 관계)은 `constraints/system.xdc`에 있다. 타이밍 위반 분석 절차는 `docs/system-timing-closure.md`에 있다.

| 구성요소 | 역할 | 핀 |
|---|---|---|
| CPU (`cpu::Cpu`) | MMIX 코어, AXI 마스터, MIG `ui_clk` 100 MHz | 없음 |
| 주소 디코더 | CPU가 RAM(AXI)과 MMIO를 나누고, `MmioDecoder`가 MMIO를 장치별로 나눈다 | 없음 |
| DMA 모듈 | DDR3 접근을 모으고 RAM 핀을 배선한다(아래) | DDR3 |
| HDMI (`hdl-util/hdmi`) | 영상과 오디오를 TMDS로 직접 낸다 | `hdmi_*` |
| OPL3 (`gtaylormb/opl3_fpga`) | 음악(FM 합성) | 없음 |
| 오디오 믹서 | 효과음과 OPL3 출력을 섞어 HDMI로 보낸다(아래) | 없음 |
| USB HID 호스트 (`m1nl/usb_hid_host`) | 조이스틱 입력(low-speed, 12 MHz). 리포트 해석은 `usb::UsbHid`가 한다. 수신 바이트 strobe 한 곳을 고친 사본을 쓴다(`crosscompiler/builtins.py` `EXTERNAL_PATCHES`) | `usb_dp`, `usb_dm` (J11 3·4번) |
| SD 카드 | 파일 시스템 저장소 | `sd_*` |
| 타이머 (`timer::Timer`) | 리셋 이후 µs (ui_clk 100분주) | 없음 |
| 클럭·리셋 | 200 MHz 차동 입력(System의 `DiffClockIn`이 받아 MIG와 나눠 쓴다), MIG `ui_clk`, HDMI 픽셀 클럭, OPL3 클럭, USB 12 MHz(200 MHz에서 PLL) | `sys_clk_p`, `sys_rstn` |

보드의 7세그먼트는 폴트 에러 코드 표시에만 쓴다(아래 "전원과 폴트"). UART와 LED는 쓰지 않는다.
핀 배정은 `board/PA100T-EDU/pins.xdc`에 있다.

디버그 빌드(`build.sh [보드명] system --debug`)는 `board.tcl`의 `DEBUG_FEATURES`(`debug_panel`, `jtag_debug`)를 켠다. `debug::DebugPanel`(`pseudo/debug/panel.pseudo`)이 보드 DIP 스위치와 키를 조이스틱 입력으로 바꾸고, `UsbHid`가 USB 조이스틱 입력과 OR로 합친다. STATUS 장치 종류는 게임패드로 나가므로 드라이버와 OS는 그대로다. 이 빌드에서 nRST(R14)는 보드 리셋 대신 P이고, MIG 리셋 입력은 쓰지 않는다.

| 보드 입력 | 조이스틱 |
|---|---|
| SW1~SW8 (J9) | 큰 버튼 a b c d w x y z |
| SW9~SW14 (J10) | 위, 아래, 왼쪽, 오른쪽, p, m (SW15·SW16 없음) |
| KEY1 / KEY2 / KEY3 | 왼쪽 / 위(앞) / 오른쪽 |
| nRST | p |

스위치는 ON이 눌림이다. 입력은 약 10 ms마다 표본을 떠서 튐을 거른다.

`jtag_debug`는 비트스트림을 올리는 JTAG 연결을 디버깅에 사용한다.

- USER1(상태): CPU 정지 PC, 에러 코드와 폴트 원인, 타임아웃, 마지막으로 오류 응답을 받은 MMIO 주소, 콘솔에 쌓인 바이트 수, HDMI 프레임 횟수, USB HID 코어 상태(장치 종류, 오류, 동작 중, D+/D− 핀 값, 리포트·오류 횟수, 마지막 리포트, 열거 때 읽은 VID/PID), OPL3 경로(addr·data 쓰기 횟수와 마지막 값, 코어 샘플 수, 믹서가 받은 샘플 수, 0이 아닌 샘플·출력 수, 쓴 OPL 레지스터 사본 512바이트를 줄 번호로 골라 한 줄씩). `opl` 모드가 사본 전체를 출력한다. 오디오 크기(OPL 코어 출력, 믹서가 쓴 OPL 샘플, 효과음, HDMI로 가는 최종 샘플의 최대 |L|, 합산 포화 횟수)도 보이고, `capture` 모드는 audio_tick 1024번의 {OPL, 효과음, 최종} 왼쪽 샘플을 담아 출력한다.
- USER2(콘솔): MMIO 블록 16에 쓴 글자(커널 표준 출력)를 4096바이트 링에 쌓아 두고 한 바이트씩 꺼낸다. 가득 차면 새 글자를 버린다.
- USER3(실행 기록): 가장 최근 제어 흐름 이벤트 256개의 출발 PC, 명령어, 목적지를 저장한다. 폴트가 나면 기록을 고정한다.
- USER4(입력): `debug_panel`의 게임패드 A에 약 0.34초 동안 눌림을 보낸다.
- 콘솔과 상태는 MIG 리셋만 받아 꺼짐·켜짐과 폴트 재시작 뒤에도 남는다.
- 도구: `vivado -mode batch -nojournal -nolog -source tools/jtag_debug.tcl -tclargs status`. `console`은 글자를 읽고, `trace`는 고정된 실행 기록을 읽는다. 메뉴에서 `press-a`는 A를 누르고, `repro`는 A를 누른 뒤 폴트를 기다려 상태와 실행 기록을 출력한다.

## 전원과 폴트

`PowerControl`(`pseudo/power/power.pseudo`)이 켜짐·꺼짐·폴트 상태와 P 버튼을 맡는다. 전원 회로, USB HID, 클럭 생성기만 MIG 리셋을 받고, CPU와 나머지 장치, Dma의 AXI 쪽은 전원 회로의 `run_reset`을 받는다. 실제 전원 차단은 전원 코드를 뽑는 것뿐이다.

- 꺼짐: CPU와 장치를 리셋 상태로 묶어 화면과 소리를 끊는다. USB HID와 전원 회로만 동작한다. 켜지면 부트 ROM부터 시작한다(DDR3 보정은 다시 하지 않는다). 보드 전원 투입과 보드 리셋 뒤에는 켜짐이다.
- 폴트: CPU는 스스로 멈춘 그대로 두고 OPL3와 믹서만 리셋한다. 화면은 부팅 때의 시험 패턴(바둑판)으로 바뀌어 크래시가 났음을 알린다. 비프음 세 번을 내고, 7세그먼트가 있는 보드(보드 기능 `seven_segment`)는 에러 코드를 16진수 4자리로 표시한다. 재시작하지 않는다.
- 비프음(`power::Beeper`): 한 번 울림은 166 ms 소리와 166 ms 쉼이다. 종류마다 음 높이가 다르다. 소리 구간 동안 믹서 출력 대신 HDMI 오디오로 낸다.
  - 1번(약 3초마다, 약 769 Hz): 동작 중. BIOS가 시작할 때 시스템 제어 BEEP의 [8]을 켜고, 커널이 nnix 메뉴 준비나 앱의 첫 화면(`sys_video_present`)에서 끈다.
  - 2번(약 385 Hz): 성공적으로 완료. nnix 메뉴가 준비되면(부팅 완료) BEEP에 2를 쓴다.
  - 3번(약 1538 Hz): 에러(폴트). 폴트가 시작될 때 하드웨어가 직접 낸다. 폴트 동안은 다른 비프음을 무시한다.
- P 버튼: 평소에는 일반 USB 버튼이며 OS에는 뗄 때 전달한다(USB BUTTONS의 p는 뗀 뒤 1, 읽으면 0). 3초 누르면 꺼짐 ↔ 켜짐이고 폴트는 꺼짐으로 본다. 폴트에서는 누르기만 해도 처음부터 재시작한다. 상태를 바꾼 누름은 OS에 보내지 않는다.

에러 코드:

| 코드 | 원인 |
|---|---|
| `1xxx` | CPU. `1001` 접근 오류, `1002` 미지원·무효 명령, `1003` 산술 trip |
| `2xxx` | 보드(버스·장치). `2001` MMIO 타임아웃, `2002` DDR(AXI) 타임아웃 |
| `3xxx` | BIOS. 하위 값은 `nnix-os/rom/rom.inc` `ERR_*`(1 SD, 2 마운트, 3 OS 없음, 4 실행파일 없음, 5 읽기, 6 이미지 형식, 7 메모리) |
| `4xxx` | 커널. 하위 값은 `nnix-os/kernel/sys.h` `KERNEL_FAULT_*`(1 nnix.os 없음) |
| `5xxx` | 분류가 애매하거나 알 수 없는 오류. `5000`은 원인 없이 난 CPU fault |

CPU fault는 타임아웃(`2xxx`)을 CPU 원인보다 먼저 고른다. 타임아웃은 CPU에 접근 오류로도 보이기 때문이다. CPU 원인이 여럿이면 접근 오류, 미지원, trip 순서다.

BIOS와 커널은 시스템 제어 FAULT(0x08)에 코드를 쓴 뒤 멈춘다. 커널은 소프트웨어 크래시가 연속으로 다시 나면 OFF(0x10)에 써서 꺼짐으로 간다. 소프트웨어 크래시의 원인은 nnix 메인 화면에만 표시한다.

## DMA 모듈
`Dma`(`pseudo/dma/`)는 DDR3를 읽고 쓰는 경로를 한 모듈에 모은다. 맡는 일은 RAM 쪽 하나다.
모든 신호는 MIG `ui_clk` 도메인이다.

- MIG(`Mig` 내장 소자, IP `mig_7series_0`): 설정은 `board/PA100T-EDU/mig.prj`로,
  원격 Vivado 프로젝트(`vivado/vivado.srcs/sources_1/ip/mig_7series_0/mig_a.prj`)의 설정에서 좁은 버스트 지원을 끄고 시스템 클럭을 No Buffer로, `sys_rst` 핀을 No connect로 바꿨다. 리셋은 System이 보드 리셋(R14, `sys_rstn`)을 받아 넘긴다.
  모든 AXI 마스터가 32바이트 전체 폭(arsize/awsize 5)으로만 접근한다.
  No Buffer라서 200 MHz(R4/T4) 입력 버퍼는 System이 두고, 버퍼를 거친 클럭(`sys_clk`)을 MIG와 다른 클럭 생성기가 함께 쓴다.
  DDR3 400 MHz, AXI 주소 30비트·데이터 256비트·ID 4비트.
  CPU의 AXI(`pseudo/axi/axi.pseudo`)는 이 IP에 맞춘다.
- `ReadArbiter`: CPU, HDMI, 효과음, 렌더 가속기의 읽기를 중재한다. 우선순위는 HDMI > 효과음 > 렌더 가속기 > CPU이고,
  ARVALID부터 RLAST까지 한 쪽을 유지해 한 번에 버스트 하나만 진행한다.
- `ReadStream` 3개(HDMI, 효과음, 렌더 가속기): 장치가 `start`로 주소와 beat 수를 주면 32바이트 beat를
  버스트(512바이트 경계 안, 최대 16 beat)로 읽어 `valid`·`data`로 낸다.
  장치가 `space`(16 beat를 받을 자리)를 낼 때만 버스트를 요청한다. `start`는 `busy`=0일 때만 받는다.
- `WriteArbiter`: CPU와 프레임 변환기의 쓰기를 중재한다. 둘이 함께 기다리면 번갈아 고르고,
  AWVALID나 WVALID부터 B 응답까지 한 쪽을 유지해 한 번에 거래 하나만 진행한다.
- `WriteStream`(프레임 변환기): 장치가 `start`로 주소와 beat 수를 주면, 장치가 `valid`로 내는 beat(`data`, 바이트별 `strobe`)를
  버스트(512바이트 경계 안, 최대 16 beat)로 쓴다. 버스트마다 AW, W, B를 차례로 진행한다. `start`는 `busy`=0일 때만 받는다.
- MIG AXI reset(`aresetn`)은 `ui_clk_sync_rst`를 한 클록 늦춰 반전한다.
- 바깥 포트: `sys_clk`(200 MHz, 입력 버퍼를 거친 것), `reset_n`, DDR3 핀(`Ddr3Pins`), `clock`·`reset`·`calibrated`(CPU로).

HDMI와 효과음 장치의 핀, 레지스터, FIFO와 클록 도메인 변환은 각 장치가 맡는다.

DDR에서 직접 읽어야 하는 이유:

- HDMI는 픽셀 클럭마다 픽셀을 받아야 한다. 프레임 형식은 RGB 24비트(`stride = width × 3`)라
  640×480 한 프레임이 921,600바이트로, 전체 BRAM(135타일 × 36Kb, 약 607KB)에 들어가지 않는다.
- 드라이버는 프레임과 효과음 버퍼를 DDR 주소로 넘긴다
  (`drivers/PA100T-EDU/video.c`의 `dma_addr`, `drivers/fpga/audio.c`의 `sfx_buf_ptr`).

## 프레임 변환기

`FrameConvert`(`pseudo/frame/frame.pseudo`)는 CPU가 그린 320×200 8비트 화면(팔레트 번호)을 640×480 RGB 24비트 프레임으로 바꿔 DMA로 RAM에 쓰고, 다 쓰면 HDMI에 그 프레임으로 바꾸라고 요청한다. 레지스터 배치는 `drivers/fpga/frame.c`, 앱 쪽 사용법은 `nnix-os/kernel/device/frame.h`에 있다.

- 원본 창(블록 RAM 64KB, 320×200 바이트 사용)이 CPU의 화면이다. CPU는 모든 크기로 읽고 쓴다.
- ctrl에 시작을 쓰면 원본 창과 팔레트(256칸)를 변환용 블록 RAM으로 복사한다(2049클록). 복사 동안 원본 창 접근은 ack를 미루고, 복사가 끝나면 CPU는 다음 화면을 그린다.
- 변환은 화소 두 개를 한 클록에 만든다. 가로는 2배, 세로는 레터박스 안 높이(`bottom - top`)에 맞춰 원본 줄을 반복한다. 레터박스 밖은 검정이다.
- 출력 버퍼 3개를 차례로 쓴다. 다음 출력 버퍼는 마지막으로 요청한 버퍼의 다음 번호라, ready(복사·변환이 끝나고 요청한 프레임이 화면에 나옴)일 때 화면에 쓰이지 않는다.
- 글자 마스크 창(640×480비트, 줄 간격 128바이트): 비트가 1인 화소는 변환기가 쓰지 않는다(WSTRB=0). CPU가 그 화소(글자)를 다음 출력 버퍼에 먼저 그린다. 변환기는 읽은 줄을 0으로 지우고, 변환 동안 마스크 창 접근은 ack를 미룬다.
- 렌더 가속기도 원본 창에 쓰고 읽는다(아래 "렌더 가속기"). CPU 접근과 복사가 우선이다.
- 블록 RAM: 원본 창과 변환용 원본 각 2048×256비트, 글자 마스크 512×640비트, 팔레트 3벌(CPU 쪽, 변환용 2벌) 256×24비트, 출력 FIFO 64×288비트.

## 렌더 가속기

`RenderAccel`(`pseudo/render/`)은 둠의 픽셀 반복을 종류별 코어가 한 클록에 화소 하나씩 그린다. 레지스터 배치는 `pseudo/render/render.pseudo` 머리말과 `drivers/fpga/render.c`, 앱 쪽 사용법은 `nnix-os/kernel/device/render.h`에 있다. 코어 수의 근거는 `RENDER_PLAN.md`에 있다.

- 기둥(`ColumnCore`, R_DrawColumn): 명령마다 텍스처 기둥 5 beat를 DDR에서 읽는다. 기둥 버퍼가 두 칸이라 그리는 동안 다음 명령을 읽는다. frac은 23비트 덧셈 하나로 진행하고 색인은 frac[16..23]이다.
- 바닥·천장(`SpanCore`, R_DrawSpan): flat 버퍼 두 벌에 주소 tag를 붙여, flat이 바뀔 때만 129 beat를 읽는다. 그리는 동안 다음 명령의 flat을 다른 벌로 읽는다. xfrac·yfrac은 22비트 덧셈 둘, 색인은 `{yfrac[16..22], xfrac[16..22]}`이다.
- 어둡게 하기(`DarkenCore`, V_DarkenScreen): 원본 창 32바이트 칸을 읽어 colormap을 거쳐 같은 자리에 쓴다.
- 코어마다 명령 FIFO 16칸과 colormap(34×256바이트) 한 벌을 둔다. 넣기 레지스터는 FIFO에 자리가 날 때까지 ack를 미룬다.
- 원본 창 쓰기는 CPU가 쓰지 않는 클록에 세 코어가 돌아가며 받는다. 쓰는 화소가 겹치는 명령 사이의 순서는 소프트웨어가 status로 기다려 맞춘다.
- CPU 캐시가 write-through라 가속기가 DDR에서 읽는 텍스처는 늘 최신이다.

## 오디오

오디오는 두 장치로 나눈다.

| 장치 | MMIO 블록 | 레지스터 | 소리 |
|---|---|---|---|
| OPL3 | `FPGA_BLOCK_OPL` 0xFFFF | addr, data, status(bit0 busy) | 음악. CPU가 레지스터에 쓴다 |
| 오디오 믹서 | `FPGA_BLOCK_AUDIO_MIX` 0xFFFE | sfx_buf_ptr, sfx_buf_len, sfx_sample_rate, ctrl(bit0 시작) | 효과음. 16비트 PCM 11025 Hz를 DDR에서 읽는다 |

레지스터 배치는 `drivers/fpga/audio.c`, 블록 번호는 `drivers/fpga/memmap.c`에 있다.

OPL3(`audio::OplDevice`):

- `gtaylormb/opl3_fpga`를 고치지 않고 쓴다(`Opl3` 내장 소자). 패키지 기본값(`CLK_FREQ` 12.727 MHz)에 맞춰 PixelClock MMCM에서 12.727 MHz를 주므로 원 칩과 같은 49.716 kHz 샘플과 음 높이가 나온다.
- addr 쓰기는 OPL 버스 주소 0/2(bit8 뱅크), data 쓰기는 1/3으로 코어의 두 클록 FIFO에 넣는다. status bit0(busy)은 쓰기 뒤 32클록 동안 1이다.

믹서(`audio::Mixer`):

- ctrl 요청마다 `sfx_buf_ptr`부터 `sfx_buf_len` 바이트를 Dma의 효과음 읽기 스트림으로 읽어 FIFO에 이어 붙인다. 앞 버퍼 읽기가 끝나야 다음 요청을 시작하고, 포인터가 0이면 읽지 않는다.
- 효과음 버퍼는 16비트 스테레오(L, R)이고 MMIX big-endian 바이트 순서다.
- HDMI 오디오 샘플(약 44.06 kHz, `AUDIO_RATE` 44100)마다 효과음과 OPL3 샘플을 더하고 16비트 범위로 자른다. 보간은 하지 않는다.
  - 효과음: 누산기에 `sfx_sample_rate`를 더해 44100 이상이 될 때만 다음 샘플로 넘어간다. 11025 Hz면 같은 샘플을 4번 낸다. 44100보다 높은 샘플레이트는 지원하지 않는다.
  - OPL3: 49.716 kHz 샘플 중 그때의 최신 값을 쓴다(약 11%는 버려진다).
- 섞은 값은 HDMI 모듈의 `audio_sample_word[2]`와 `clk_audio`로 영상과 함께 보낸다. 별도 오디오 핀은 없다.

MIDI 음악은 커널(`nnix-os/kernel/midi.c`)이 GENMIDI 악기 정의로 OPL3 레지스터 쓰기로 바꿔 이 장치에 쓴다.

## 서드파티 단독 합성 측정값

out-of-context 합성 결과다.

| 모듈 | LUT | FF | BRAM | DSP |
|---|---|---|---|---|
| OPL3 | 1,110 | 826 | 1 | 1 |
| HDMI (640×480) | 645 | 635 | 0 | 0 |
| USB HID | 646 | 309 | 0 | 0 |
