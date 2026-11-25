# System 설계 제약. 보드 핀 배정(board/<보드>/pins.xdc)과 달리 보드와 무관한 설계 자체의 제약이다.
# build.tcl이 합성 뒤에 읽는다(인스턴스 핀 이름이 합성 결과에 있어야 한다).

# HDMI 화소 클럭(PixelClock MMCM 출력)과 MIG ui_clk(clk_pll_i)은 같은 sys_clk에서 나오지만
# 두 도메인 사이는 AsyncFifo와 2단 동기화로만 넘긴다. 비동기로 선언해 교차 경로를 타이밍 계산에서 뺀다.
# 선언이 없으면 주기가 정수배가 아닌 두 클럭의 최소 에지 간격(0.159 ns)을 요구 시간으로 잡는다.
set_clock_groups -asynchronous \
    -group [get_clocks -of_objects [get_pins -hier -filter {NAME =~ */mmcm/CLKOUT*}]] \
    -group [get_clocks clk_pll_i]
