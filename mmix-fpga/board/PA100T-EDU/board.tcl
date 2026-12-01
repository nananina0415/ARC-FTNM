################################
# **사용하는 보드에 맞게 변경할 것** #
################################

# 보드 종속 설정 — PA100T-EDU (xc7a100tfgg484-2)
set PART      "xc7a100tfgg484-2"
set HW_DEVICE "xc7a100t_0"
set XDC_FILE  [file join [file dirname [file normalize [info script]]] pins.xdc]
# MIG(mig_7series_0) 설정: DDR3 400MHz, 시스템 클럭 200MHz 차동(R4/T4), AXI ID 4비트
set MIG_PRJ   [file join [file dirname [file normalize [info script]]] mig.prj]
# 보드 기능: 의사코드의 `when <기능> { ... }` 블록을 켠다. build.sh가 이 줄을 읽어 crosscompiler --feature로 넘긴다
#   seven_segment: 4자리 7세그먼트(SEG1, pins.xdc의 seg1_led·seg1_sel)
set FEATURES  {seven_segment}
# 디버그 빌드(build.sh --debug)에서만 켜는 보드 기능
#   debug_panel: DIP 스위치 SW1~SW16·KEY1~KEY3·nRST를 조이스틱 입력으로 쓴다(pins.xdc의 debug_sw·debug_key, nRST는 P)
#   jtag_debug:  JTAG 사용자 체인 USER1(상태)·USER2(콘솔, MMIO 블록 16)를 둔다. tools/jtag_debug.tcl로 읽는다
set DEBUG_FEATURES {debug_panel jtag_debug}
