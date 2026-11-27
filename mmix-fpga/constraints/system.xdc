# System 설계 제약. 보드 핀 배정(board/<보드>/pins.xdc)과 달리 보드와 무관한 설계 자체의 제약이다.
# build.tcl이 합성 뒤에 읽는다(인스턴스 핀 이름이 합성 결과에 있어야 한다).

# PixelClock MMCM의 출력: CLKOUT0 OPL3 12.727 MHz, CLKOUT1 화소 25.2 MHz, CLKOUT2 TMDS 126 MHz.
# UsbClock PLL의 출력: CLKOUT0 USB 12 MHz.
# 네 도메인(ui_clk, 화소, OPL3, USB)은 모두 같은 sys_clk에서 나오지만 서로 AsyncFifo와 2단 동기화로만 넘긴다.
# 비동기로 선언해 교차 경로를 타이밍 계산에서 뺀다. 선언이 없으면 주기가 정수배가 아닌 두 클럭의
# 최소 에지 간격(예: 화소와 ui_clk 사이 0.159 ns)을 요구 시간으로 잡는다.
set_clock_groups -asynchronous \
    -group [get_clocks -of_objects [get_pins -hier -filter {NAME =~ */mmcm/CLKOUT1 || NAME =~ */mmcm/CLKOUT2}]] \
    -group [get_clocks -of_objects [get_pins -hier -filter {NAME =~ */mmcm/CLKOUT0}]] \
    -group [get_clocks -of_objects [get_pins -hier -filter {NAME =~ */usb_pll/CLKOUT0}]] \
    -group [get_clocks clk_pll_i]
