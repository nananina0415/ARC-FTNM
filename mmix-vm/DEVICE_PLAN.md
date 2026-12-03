# 주변장치 구현 계획

mmix-vm이 흉내 내는 보드(`MMIX_BOARD`, 지금은 PA100T-EDU)의 RAM과 MMIO 장치를 `src/machine/`에 구현한다. 단계마다 체크하고 커밋한다.

## 기준

- FPGA용으로 빌드한 바이너리(BIOS ROM, nnix 커널, 앱)가 그대로 돌아야 한다(CPU_PLAN.md의 기준과 같다). 장치 주소와 레지스터 동작은 FPGA 의사코드(`mmix-fpga/pseudo/`)와 드라이버(`drivers/`)를 따른다.
- 이번 범위는 호스트와 연결이 필요 없는 장치다. 창·전체 화면, 소리 출력, 조이스틱 입력은 뒤 단계에서 한다.
- 장치는 기능만 흉내 낸다. FPGA의 처리 시간(SD 바이트 전송, OPL busy, 프레임 복사·변환, vsync 반영 대기)은 즉시 끝난 것으로 둔다.
- 표준 라이브러리만 쓴다.

## 메모리 맵 (PA100T-EDU, `mmix-fpga/pseudo/system/mmio_decoder.pseudo`)

- RAM: 주소 [0, MEM_SIZE). MEM_SIZE는 보드의 `board.ld`. 쓴 64 KB 단위만 잡는다.
- MMIO: 주소 [2^48, 2^49)의 오프셋, 블록 = 오프셋 / 4096. boot=1이면 [0, 2^16)도 같은 오프셋의 MMIO(부트 ROM)다.
- 블록 0~15 부트 ROM, 16 콘솔, 17 SD, 24~27 HDMI, 34 타이머, 35 USB, 0xFF80~0xFFBF 프레임 변환기, 0xFFFC 렌더 가속기, 0xFFFD 시스템 제어, 0xFFFE 믹서, 0xFFFF OPL. 그 밖은 오류.
- 읽기는 옥타 단위로 읽어 필요한 바이트를 고른다. 부분 쓰기(옥타가 아닌 store)는 프레임 변환기만 받고, 다른 장치로 가면 오류다.

## 단계

- [x] 1. 버스: RAM, MMIO 디코더, boot 겹침, `Bus` 구현
- [x] 2. 부트 ROM, 시스템 제어(boot·FAULT·OFF·BEEP), 실행 루프(`mmix-vm --rom`)
- [x] 3. 타이머(호스트 단조 시계 µs), 콘솔(표준 출력)
- [x] 4. SD: SPI 레지스터와 카드 명령(CMD0·8·55·41·58·16·17·24), 디스크 이미지 파일(`--sd`)
- [x] 5. 프레임 변환기(원본 창·팔레트·출력 버퍼 3개·글자 마스크·변환)와 HDMI 레지스터, 현재 화면 PPM 저장(`--ppm`)
- [x] 6. OPL, 믹서, USB 레지스터(소리·입력 없음, USB는 장치 없음)
