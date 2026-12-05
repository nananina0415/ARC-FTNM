# System 타이밍 위반 분석과 해결

`build.sh PA100T-EDU system` 결과가 타이밍을 맞추지 못할 때 원인을 찾는 절차와, SD·HDMI를 붙인 System에서 실제로 찾은 원인과 해결을 적는다.

## 배경과 경위

2026-11-24~25, System에 SD(`sd::SdSpi`)와 HDMI(`hdmi::HdmiOut`)를 붙인 뒤의 일이다.

1. CPU와 Dma만 있던 System은 타이밍을 통과했다(WNS +0.318 ns). SD·HDMI를 붙인 첫 빌드는 비트스트림까지 나왔지만 WNS −5.645 ns, 위반 끝점 87개였다. 위반은 화소 클럭 ↔ ui_clk 사이 22개와 ui_clk 안 65개였고, ui_clk 안 최악은 MIG 내부 경로(−0.786 ns)였다.
2. 처음에는 원인을 확인하지 않은 채 클럭 교차 예외와 구현 옵션 강화를 해결책으로 제안했다. 원인부터 확인하기로 하고 두 빌드의 배선 결과를 열어 비교했다. 교차 경로는 예외가 없어 요구 시간이 0.159 ns였고, MIG 내부 경로는 로직이 같은데 배치가 달라져 배선이 길어진 것이었다.
3. 보드 튜토리얼(Microblaze_LED)의 MIG 설정과 비교해 차이(AXI ID 폭, 좁은 버스트, XADC, 시스템 클럭 버퍼, sys_rst 핀)를 찾았다. 우리 AXI 마스터는 전체 폭만 쓰므로 좁은 버스트만 껐다. MIG 설정은 GUI 없이 `mig.prj`를 고치고 빌드가 IP를 다시 생성하게 했다. MIG 내부 위반은 사라졌지만 CPU 경로 27개(최악 −0.686 ns)가 남았다.
4. 남은 CPU 경로를 이전 빌드와 비교하니 회로와 fan-out은 같고 배치가 넓게 퍼져 배선이 2.5 ns 늘었다. 왜 퍼졌는지는 그 데이터로 구분할 수 없었다.
5. 배치가 퍼지는 원인과 해결법을 AMD 문서(UG906, UG949, UG1388)에서 찾고, 공개된 FPGA용 Claude 스킬도 검토했다. 스킬은 일반 체크리스트이거나 내용을 확인할 수 없어 쓰지 않았다.
6. 문서의 분석(`report_design_analysis` 경로 특성·혼잡)을 두 빌드에 돌렸다. 혼잡은 없었고, 교차 경로가 위반 1~22위를 차지했다. 문서의 해결책을 한 가지씩 바꾼 변형 구현 5개를 같은 합성 결과에서 돌렸고, 교차 예외 한 줄만 넣은 변형에서 CPU 위반이 모두 사라졌다. 이로써 원인이 교차 예외 누락으로 좁혀졌다.
7. 예외와, 여유를 조금 더 주는 구현 옵션 강화(변형 B)를 빌드에 적용했다. pblock(변형 E)은 관리 부담 때문에 보류했다.

이 과정에서 정리한 분석 순서가 아래 "분석 절차"다.

## 분석 절차

모든 명령은 원격 Vivado(2025.2)에서 저장소의 `build/mmix-fpga/system/system_routed.dcp`를 연 뒤 실행한다. 비교할 이전 빌드의 체크포인트가 있으면 같은 명령을 두 쪽에 돌려 차이를 본다.

1. 위반을 클럭 쌍별로 나눈다. `report_timing_summary`의 Intra/Inter Clock Table에서 어느 클럭 안, 어느 클럭 사이에서 위반이 나는지 본다.
2. 클럭 사이 위반은 요구 시간(requirement)과 예외를 본다. `get_property REQUIREMENT`가 비정상적으로 작고(예: 0.159 ns) `report_exceptions -to <끝점>`이 "No valid timing exceptions found"이면 클럭 도메인 교차 제약이 없는 것이다.
3. 클럭 안 위반은 경로 특성을 본다. `report_design_analysis -setup -max_paths 30`으로 로직 단수, 로직/배선 지연 비율, fan-out을 확인한다. 같은 경로를 이전 빌드와 비교해 로직이 같고 배선만 늘었는지 본다.
4. 혼잡을 확인한다. `report_design_analysis -congestion`에서 level 5 이상 영역이 없으면 혼잡은 원인이 아니다.
5. 배치를 비교한다. 모듈별 셀의 `LOC`(SLICE X/Y) 범위와 중앙값, 위반 경로가 지나는 셀 위치를 이전 빌드와 비교한다.
6. 변형 구현으로 원인을 가린다. `system_synth.dcp`에서 제약이나 구현 옵션 하나만 바꾼 구현을 병렬로 돌려 위반 변화를 본다. 한 가지만 다른 변형끼리 비교해야 원인을 구분할 수 있다.

시도할 수 있는 해결과 AMD 문서(UG906, UG949, UG1388)의 근거:

| 해결 | 방법 | 맞는 경우 |
|---|---|---|
| 클럭 교차 예외 | `set_clock_groups -asynchronous`, `set_max_delay -datapath_only` | 동기화기·비동기 FIFO로만 넘기는 클럭 사이 |
| 구현 옵션 강화 | `place_design -directive ExtraTimingOpt`, `phys_opt_design`, `route_design -directive Explore` | 여유를 조금 더 얻을 때 |
| 로직 퍼뜨리기 | `place_design -directive AltSpreadLogic_*` / `SpreadLogic_*` | 혼잡이 있을 때 |
| fan-out 복제 | 합성 `MAX_FANOUT`, `phys_opt_design -force_replication_on_nets` | 위반 경로에 큰 fan-out net이 있을 때 |
| 배치 영역 | `create_pblock`, `resize_pblock` | 관련 로직이 넓게 퍼질 때. 영역이 좁으면 오히려 퍼지게 만들 수 있다 |
| 파이프라인 분할 | 의사코드에서 단계 나누기 | 로직 단수 자체가 주기에 비해 깊을 때 |

## SD·HDMI를 붙인 System의 위반

### MIG 내부 위반

MIG 좁은 버스트 지원을 켠 설정에서는 ui_clk 안 위반 65개 중 최악이 MIG 내부 `u_axi_mc/axi_mc_w_channel_0/wready_reg` → `ui_wr_data0/write_buffer.wr_buffer_ram[*]`(−0.786 ns, 배선 94%)였다. 모든 AXI 마스터가 32바이트 전체 폭으로만 접근하므로 `mig.prj`의 `C0_S_AXI_SUPPORTS_NARROW_BURST`를 0으로 했고, 이후 MIG 내부 경로는 위반에서 사라졌다(LUT 19,415 → 18,134).

### 증상

좁은 버스트를 끈 MIG 기준 결과: WNS −5.658 ns, 위반 끝점 49개.

- 화소 클럭 ↔ ui_clk(`clk_pll_i`) 22개: HDMI `AsyncFifo`(XPM) 안의 gray 포인터 동기화와 reset 동기화 경로.
- ui_clk 안 27개: 모두 CPU 경로. 최악은 `control/ex_fwd1` → `control/post_value`(−0.686 ns).

같은 CPU 경로가 CPU와 Dma만 있던 빌드에서는 +1.162 ns였다.

| `ex_fwd1` → `post_value` | CPU+Dma 빌드 | SD·HDMI 추가 빌드 |
|---|---|---|
| 데이터 경로 | 8.779 ns | 10.552 ns |
| 로직 지연 | 3.333 ns (20단) | 2.615 ns (17단) |
| 배선 지연 | 5.446 ns | 7.937 ns |
| 경로 셀 위치 | Y85~115 | Y57~102 |
| CPU 셀 Y 중앙값 | 108 | 89 |

혼잡은 두 빌드 모두 level 5 이상 영역이 없었다.

### 원인

화소 클럭과 ui_clk은 같은 `sys_clk`에서 나온 관련 클럭이라, 예외가 없으면 Vivado가 교차 경로를 동기 경로로 계산한다. 주기(39.683 ns, 10 ns)가 정수배가 아니어서 요구 시간이 0.159 ns가 되고, 이 경로들이 위반 1~22위를 차지한다. XPM FIFO가 붙이는 클럭 교차 제약은 이 빌드 흐름에서 적용되지 않았다(`report_exceptions` 결과 없음, 적용되지 않은 이유는 확인하지 않음).

타이밍 기반 배치가 이 불가능한 경로를 우선하면서 CPU 로직이 넓게 퍼졌고, 깊은 CPU 경로의 배선 지연이 늘었다. 아래 변형 A가 예외 한 줄만 다르고 CPU 위반이 모두 사라진 것이 근거다.

### 변형 구현 결과

모두 같은 `system_synth.dcp`에서 출발했다. B~E는 A의 예외를 포함한다. 각 한 번씩 돌린 값이다.

| 변형 | 내용 | WNS | ui_clk 위반 |
|---|---|---|---|
| 기준 | 예외 없음, 기본 옵션 | −5.658 ns | 27개 |
| A | `set_clock_groups -asynchronous`만 추가 | +0.190 ns | 0 |
| B | A + `ExtraTimingOpt`, `phys_opt_design -directive AggressiveExplore`, `route_design -directive Explore`, 배선 후 `phys_opt_design` | +0.213 ns | 0 |
| C | B에서 배치를 `AltSpreadLogic_high`로 | +0.213 ns | 0 |
| D | A + `ex_fwd*` 출력 net 복제 | +0.112 ns | 0 |
| E | A + CPU를 `CLOCKREGION_X0Y1:CLOCKREGION_X1Y2` pblock에 | +0.322 ns | 0 |

### 적용

- `constraints/system.xdc`: 화소 클럭(PixelClock MMCM 출력)과 `clk_pll_i`를 비동기 그룹으로 선언한다. OPL3를 붙이면서 같은 MMCM의 OPL3 클럭(CLKOUT0)도 별도 그룹으로 넣었다. 인스턴스 핀으로 클럭을 찾으므로 `build.tcl`이 합성 뒤에 읽는다.
- `build.tcl`: 변형 B의 구현 옵션을 쓴다.

E(pblock)는 여유가 가장 컸지만 CPU가 커질 때마다 영역을 다시 잡아야 해서 쓰지 않는다. 주변장치를 더 붙여 여유가 부족해지면 다시 검토한다.

새 클럭 도메인을 추가하면 같은 방식으로 `constraints/system.xdc`에 관계를 선언한다.
