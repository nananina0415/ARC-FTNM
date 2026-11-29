# PA100T-EDU (xc7a100t FGG484) 핀 제약
# 출처: 튜토리얼 XDC + 회로도 분석

# ─── 빌드 설정 ────────────────────────────────────────────────────────────────
set_property CFGBVS VCCO [current_design]
set_property CONFIG_VOLTAGE 3.3 [current_design]
set_property BITSTREAM.GENERAL.COMPRESS true [current_design]
set_property BITSTREAM.CONFIG.CONFIGRATE 50 [current_design]
set_property BITSTREAM.CONFIG.SPI_BUSWIDTH 4 [current_design]
set_property BITSTREAM.CONFIG.SPI_FALL_EDGE Yes [current_design]

# ─── 시스템 클럭 / 리셋 ──────────────────────────────────────────────────────
# N측(R3)은 Vivado가 패키지에서 자동 추론
set_property -dict {PACKAGE_PIN R4  IOSTANDARD DIFF_SSTL15} [get_ports sys_clk_p]
set_property -dict {PACKAGE_PIN R14 IOSTANDARD LVCMOS33}    [get_ports sys_rstn]
create_clock -period 5.000 -name sys_clk [get_ports sys_clk_p]

# ─── HDMI (IT6613 인코더, TMDS 단방향 출력) ──────────────────────────────────
# N측 핀은 Vivado가 패키지 데이터에서 자동 추론
set_property -dict {PACKAGE_PIN V17  IOSTANDARD TMDS_33} [get_ports hdmi_d2_p]
set_property -dict {PACKAGE_PIN AA19 IOSTANDARD TMDS_33} [get_ports hdmi_d1_p]
set_property -dict {PACKAGE_PIN V18  IOSTANDARD TMDS_33} [get_ports hdmi_d0_p]
set_property -dict {PACKAGE_PIN Y18  IOSTANDARD TMDS_33} [get_ports hdmi_clk_p]

# ─── SD 카드 (SDIO 6핀 / SPI 4핀 하위 호환) ─────────────────────────────────
# SPI 모드: sd_clk=CLK, sd_data3=NCS, sd_cmd=MOSI, sd_data0=MISO
# SDIO 모드: 위 4핀 + sd_data1, sd_data2 추가
set_property -dict {PACKAGE_PIN AA20 IOSTANDARD LVCMOS33} [get_ports sd_clk]
set_property -dict {PACKAGE_PIN AA21 IOSTANDARD LVCMOS33} [get_ports sd_data3]
set_property -dict {PACKAGE_PIN AB21 IOSTANDARD LVCMOS33} [get_ports sd_cmd]
set_property -dict {PACKAGE_PIN AB18 IOSTANDARD LVCMOS33} [get_ports sd_data0]
set_property -dict {PACKAGE_PIN AA18 IOSTANDARD LVCMOS33} [get_ports sd_data1]
set_property -dict {PACKAGE_PIN AB22 IOSTANDARD LVCMOS33} [get_ports sd_data2]

# ─── USB 호스트 (m1nl_usb_hid_host, J11 IIC 헤더 전용) ──────────────────────
# J11 핀: 1=GND, 2=VDD_3V3, 3=B20(IO_L16P_16), 4=A20(IO_L16N_16). 보드에서 핀 구동으로 확인함
# 조이스틱 배선: VBUS→2(3.3V에서 동작 확인), GND→1, D+→3, D−→4
# 커넥터에 27Ω 직렬 저항 + 3.6V 제너 권장 (USB 전기적 보호)
set_property -dict {PACKAGE_PIN B20 IOSTANDARD LVCMOS33} [get_ports usb_dp]
set_property -dict {PACKAGE_PIN A20 IOSTANDARD LVCMOS33} [get_ports usb_dm]

# ─── UART (CH340E USB-UART 브리지, 디버그 콘솔) ──────────────────────────────
set_property -dict {PACKAGE_PIN P15 IOSTANDARD LVCMOS33} [get_ports uart_tx]
set_property -dict {PACKAGE_PIN P14 IOSTANDARD LVCMOS33} [get_ports uart_rx]

# ─── DDR3 (MIG IP 자동 생성 XDC가 담당) ─────────────────────────────────────
# mig.prj로 MIG IP를 생성할 때 제약도 함께 생성된다. 중복 지정하지 않음.

# ─── 7세그먼트 LED (SEG1) ────────────────────────────────────────────────────
# seg1_led 활성 고(a b c d e f g, 소수점), seg1_sel 활성 고 1-hot([0]이 가장 왼쪽 자리). 보드에서 확인함
set_property -dict {PACKAGE_PIN F13 IOSTANDARD LVCMOS33} [get_ports {seg1_led[0]}]
set_property -dict {PACKAGE_PIN F14 IOSTANDARD LVCMOS33} [get_ports {seg1_led[1]}]
set_property -dict {PACKAGE_PIN F16 IOSTANDARD LVCMOS33} [get_ports {seg1_led[2]}]
set_property -dict {PACKAGE_PIN E17 IOSTANDARD LVCMOS33} [get_ports {seg1_led[3]}]
set_property -dict {PACKAGE_PIN C14 IOSTANDARD LVCMOS33} [get_ports {seg1_led[4]}]
set_property -dict {PACKAGE_PIN C15 IOSTANDARD LVCMOS33} [get_ports {seg1_led[5]}]
set_property -dict {PACKAGE_PIN E13 IOSTANDARD LVCMOS33} [get_ports {seg1_led[6]}]
set_property -dict {PACKAGE_PIN E14 IOSTANDARD LVCMOS33} [get_ports {seg1_led[7]}]
set_property -dict {PACKAGE_PIN E16 IOSTANDARD LVCMOS33} [get_ports {seg1_sel[0]}]
set_property -dict {PACKAGE_PIN D16 IOSTANDARD LVCMOS33} [get_ports {seg1_sel[1]}]
set_property -dict {PACKAGE_PIN D14 IOSTANDARD LVCMOS33} [get_ports {seg1_sel[2]}]
set_property -dict {PACKAGE_PIN D15 IOSTANDARD LVCMOS33} [get_ports {seg1_sel[3]}]

# ─── 디버그: 버튼 / LED ───────────────────────────────────────────────────────
set_property -dict {PACKAGE_PIN W21 IOSTANDARD LVCMOS33} [get_ports {key[0]}]
set_property -dict {PACKAGE_PIN Y21 IOSTANDARD LVCMOS33} [get_ports {key[1]}]
set_property -dict {PACKAGE_PIN U21 IOSTANDARD LVCMOS33} [get_ports {key[2]}]

set_property -dict {PACKAGE_PIN J21 IOSTANDARD LVCMOS33} [get_ports {led[0]}]
set_property -dict {PACKAGE_PIN J19 IOSTANDARD LVCMOS33} [get_ports {led[1]}]
set_property -dict {PACKAGE_PIN H19 IOSTANDARD LVCMOS33} [get_ports {led[2]}]
set_property -dict {PACKAGE_PIN K18 IOSTANDARD LVCMOS33} [get_ports {led[3]}]
set_property -dict {PACKAGE_PIN K19 IOSTANDARD LVCMOS33} [get_ports {led[4]}]
set_property -dict {PACKAGE_PIN L19 IOSTANDARD LVCMOS33} [get_ports {led[5]}]

# ─── 디버그 조작판 (build.sh --debug, 보드 기능 debug_panel) ─────────────────────
# DIP 스위치 SW1~SW16(J9, J10)과 KEY1~KEY3(K2~K4). 모두 4.7kΩ 풀업이라 ON·눌림이 0. nRST(R14, sys_rstn)는 P로 쓴다
# 배치: SW1~SW8 a b c d w x y z, SW9~SW14 위 아래 왼쪽 오른쪽 p m, KEY1 왼쪽, KEY2 위, KEY3 오른쪽 (pseudo/debug/panel.pseudo)
set_property -dict {PACKAGE_PIN H13  IOSTANDARD LVCMOS33} [get_ports {debug_sw[0]}]
set_property -dict {PACKAGE_PIN G13  IOSTANDARD LVCMOS33} [get_ports {debug_sw[1]}]
set_property -dict {PACKAGE_PIN G15  IOSTANDARD LVCMOS33} [get_ports {debug_sw[2]}]
set_property -dict {PACKAGE_PIN G16  IOSTANDARD LVCMOS33} [get_ports {debug_sw[3]}]
set_property -dict {PACKAGE_PIN J14  IOSTANDARD LVCMOS33} [get_ports {debug_sw[4]}]
set_property -dict {PACKAGE_PIN H14  IOSTANDARD LVCMOS33} [get_ports {debug_sw[5]}]
set_property -dict {PACKAGE_PIN G17  IOSTANDARD LVCMOS33} [get_ports {debug_sw[6]}]
set_property -dict {PACKAGE_PIN G18  IOSTANDARD LVCMOS33} [get_ports {debug_sw[7]}]
set_property -dict {PACKAGE_PIN J15  IOSTANDARD LVCMOS33} [get_ports {debug_sw[8]}]
set_property -dict {PACKAGE_PIN H15  IOSTANDARD LVCMOS33} [get_ports {debug_sw[9]}]
set_property -dict {PACKAGE_PIN H17  IOSTANDARD LVCMOS33} [get_ports {debug_sw[10]}]
set_property -dict {PACKAGE_PIN H18  IOSTANDARD LVCMOS33} [get_ports {debug_sw[11]}]
set_property -dict {PACKAGE_PIN J22  IOSTANDARD LVCMOS33} [get_ports {debug_sw[12]}]
set_property -dict {PACKAGE_PIN H22  IOSTANDARD LVCMOS33} [get_ports {debug_sw[13]}]
set_property -dict {PACKAGE_PIN H20  IOSTANDARD LVCMOS33} [get_ports {debug_sw[14]}]
set_property -dict {PACKAGE_PIN G20  IOSTANDARD LVCMOS33} [get_ports {debug_sw[15]}]
set_property -dict {PACKAGE_PIN W21  IOSTANDARD LVCMOS33} [get_ports {debug_key[0]}]
set_property -dict {PACKAGE_PIN Y21  IOSTANDARD LVCMOS33} [get_ports {debug_key[1]}]
set_property -dict {PACKAGE_PIN U21  IOSTANDARD LVCMOS33} [get_ports {debug_key[2]}]
