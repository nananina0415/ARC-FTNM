# 렌더 가속기 구현 계획

둠의 픽셀 반복(R_DrawColumn, R_DrawSpan, V_DarkenScreen)을 FPGA 코어로 옮긴다. 코어는 종류마다 하나이고 1픽셀/클록으로 그린다. CPU는 명령 값을 계산해 넣기만 한다.

## 근거

- 시뮬레이터 데모 140프레임(프레임 560~700) 측정: 세 함수가 둠1 50.9%, Freedoom 31.7%의 클록을 쓴다.
- 코어 하나가 명령을 끝내는 시간(Column 32~60, Span 180~220클록)이 CPU가 명령 값을 만드는 시간(Column 약 280, Span 1,500~3,600클록)보다 짧아 종류마다 1개로 둔다.
- 추정 개선: 프레임 클록 둠1 데모 49~50%, Freedoom 데모 29.5~31% 감소.

## 구성

- MMIO 블록 `0xFFFC`. 레지스터는 `pseudo/render/render.pseudo` 머리말.
- 명령 FIFO는 코어마다 16칸. 넣기 레지스터는 FIFO에 자리가 날 때까지 ack를 미룬다.
- Column: 명령마다 원본 주소의 32바이트 정렬부터 5 beat를 기둥 버퍼(두 칸)로 읽는다. 그리는 동안 다음 명령을 읽는다.
- Span: flat 버퍼 두 벌(각 129 beat)에 주소 tag를 붙인다. 그리는 동안 다음 명령의 flat을 다른 벌로 읽는다.
- Darken: 원본 창 32바이트 칸을 읽어 colormap을 거쳐 같은 자리에 쓴다.
- colormap(34×256바이트)은 코어마다 한 벌. CPU가 시작할 때 한 번 쓴다.
- 화면 쓰기는 프레임 변환기 원본 창의 쓰기 포트를 같이 쓴다. CPU가 우선이고, 세 코어는 돌아가며 받는다. Darken 읽기도 CPU와 복사가 우선이다.
- DDR 읽기는 Dma의 네 번째 읽기 마스터. 우선순위 HDMI > 효과음 > 가속기 > CPU. CPU 캐시가 write-through라 DDR이 늘 최신이다.
- fence: 소프트웨어가 status의 busy가 모두 0이 될 때까지 기다린다. 스프라이트 앞, fuzz·번역 기둥 앞, 3D 화면 끝, 어둡게 하기 뒤.

## 단계

- [x] 1. mmix-fpga: `pseudo/render/`(RenderAccel, ColumnCore, SpanCore, DarkenCore), 프레임 변환기 화면 포트, Dma 읽기 마스터, MMIO 디코더 블록, System 배치. Verilog 생성 확인
- [x] 2. nnix-os: `kernel/device/render.h`(레지스터와 명령 넣기 인라인 함수), 장치 번호 DEV_RENDER, `sys_render_open`
- [x] 3. drivers: `drivers/fpga/render.c`, 칩 맵에 블록 0xFFFC
- [x] 4. mmix-vm: `src/machine/render.rs`, PA100T-EDU 장치 맵
- [x] 5. PureDOOM: 그리기 함수 바꿔 끼우기 API와 fence 위치
- [x] 6. apps/doom: 장치가 있으면 colormap을 올리고 API 등록
- [x] 7. 원격 합성·배치배선(WNS +0.056 ns, LUT 26,997, BRAM 120타일), 비트스트림 업로드, 측정용 doom.engine을 SD에 복사

## 보드 측정 (셰어웨어 내장 데모, 데모 전환 두 줄 뒤 셋째·넷째 70프레임 구간)

| 구간 | 가속기 전 render | 가속기 render | 가속기 전 text | 가속기 text |
|---|---|---|---|---|
| 셋째 | 36.8 ms | 19.3 ms | 3.5 ms | 10.0 ms |
| 넷째 | 40.7 ms | 19.1 ms | 3.6 ms | 10.0 ms |

- text(doom_draw_text_boxes와 조준점, 출력 버퍼 대기는 target에 따로 잰다)가 데모 구간에서 3.5 ms에서 10.0 ms로 늘었다. 가속기 전에도 타이틀 화면에서는 9.9 ms였다. 늘어난 원인은 아직 확인하지 않았다.
