# mmix-fpga Vivado 배치 빌드 스크립트
# 사용법: vivado -mode batch -source build.tcl -tclargs <보드명> [cpu|system]
#
# cpu    (기본): CPU 코어(Cpu, AXI 마스터)를 out-of-context로 합성해 사용량과 타이밍을 보고한다.
#                입력 src/cpu/sources.f, 출력 저장소의 build/mmix-fpga/synth/
# system       : 보드 최상위(System)를 합성·배치·배선하고 비트스트림을 만든다.
#                입력 src/system/sources.f·ip.txt·defines.txt, 보드 핀 제약, constraints/system.xdc, 출력 저장소의 build/mmix-fpga/system/
#                ip.txt의 Vivado IP는 build/mmix-fpga/ip/에 생성하고, 설정이 같으면 다시 만들지 않는다.

set SCRIPT_DIR [file dirname [file normalize [info script]]]
set BUILD_DIR [file join [file dirname $SCRIPT_DIR] build mmix-fpga]

if {[llength $argv] < 1 || [lindex $argv 0] eq ""} {
    error "보드명을 지정하세요. 예: -tclargs PA100T-EDU"
}
set BOARD [lindex $argv 0]
set TARGET [expr {[llength $argv] > 1 ? [lindex $argv 1] : "cpu"}]
# system에서는 build.sh가 보드별 rom.bin을 변환한 초기값 파일을 쓴다.
set ROM_MEM [expr {[llength $argv] > 2 ? [lindex $argv 2] : ""}]
if {$TARGET ni {cpu system}} {
    error "대상은 cpu 또는 system 입니다: $TARGET"
}
set BOARD_DIR "$SCRIPT_DIR/board/$BOARD"
if {![file exists "$BOARD_DIR/board.tcl"]} {
    error "board/$BOARD/board.tcl 을 찾을 수 없습니다"
}
source "$BOARD_DIR/board.tcl"

proc read_text {path} {
    set fp [open $path r]
    set text [read $fp]
    close $fp
    return $text
}

proc write_text {path text} {
    set fp [open $path w]
    puts -nonewline $fp $text
    close $fp
}

# crosscompiler가 만든 Verilog 목록을 읽는다. .sv는 SystemVerilog로 읽는다.
proc read_sources {rtl_dir} {
    set count 0
    foreach line [split [read_text "$rtl_dir/sources.f"] "\n"] {
        set path [string trim $line]
        if {$path eq ""} { continue }
        if {[file extension $path] eq ".sv"} {
            read_verilog -sv [file join $rtl_dir $path]
        } else {
            read_verilog [file join $rtl_dir $path]
        }
        incr count
    }
    puts "Verilog 파일 $count 개를 읽었다"
}

# MIG IP를 보드 설정(prj)으로 build/mmix-fpga/ip/<이름>/에 생성한다.
# 스탬프(Vivado 버전, 부품, prj 내용)가 같고 생성물이 있으면 생성·합성을 건너뛰고 읽기만 한다.
proc ensure_mig {name prj ip_root part} {
    set ip_dir "$ip_root/$name"
    set xci "$ip_dir/$name.xci"
    set stamp_file "$ip_root/$name.stamp"
    set stamp "[version -short] $part\n[read_text $prj]"
    set current [expr {[file exists $stamp_file] && [file exists $xci] && [file exists "$ip_dir/$name.dcp"]
                       && [read_text $stamp_file] eq $stamp}]
    if {$current} {
        puts "$name: 설정이 같아 생성물을 다시 쓴다 ($ip_dir)"
        read_ip $xci
        return
    }
    puts "$name: IP를 생성한다 ($prj)"
    file delete -force $ip_dir $stamp_file
    file mkdir $ip_root
    create_ip -name mig_7series -vendor xilinx.com -library ip -module_name $name -dir $ip_root
    file copy -force $prj "$ip_dir/mig_a.prj"
    set_property -dict [list CONFIG.XML_INPUT_FILE {mig_a.prj} CONFIG.RESET_BOARD_INTERFACE {Custom} \
                            CONFIG.MIG_DONT_TOUCH_PARAM {Custom} CONFIG.BOARD_MIG_PARAM {Custom}] [get_ips $name]
    generate_target all [get_ips $name]
    synth_ip [get_ips $name]
    write_text $stamp_file $stamp
}

if {$TARGET eq "cpu"} {
    set RTL_DIR "$SCRIPT_DIR/src/cpu"
    set OUT_DIR "$BUILD_DIR/synth"
    file mkdir $OUT_DIR

    # CPU 최상위 모듈과 클럭 포트 (crosscompiler가 만든 이름)
    set CPU_TOP   "s_3_cpu_3_Cpu"
    set CPU_CLOCK "s_4_port_5_clock"
    # CPU는 MIG ui_clk로 동작한다. PA-EDU MIG 설정(PHY 4:1, 400MHz DDR3)에서 ui_clk는 100MHz다.
    set CLOCK_PERIOD_NS 10.0

    read_sources $RTL_DIR

    # 합성 단계부터 클럭을 알도록 제약을 XDC로 읽는다.
    set xdc "$OUT_DIR/cpu_clock.xdc"
    write_text $xdc "create_clock -name ui_clk -period $CLOCK_PERIOD_NS \[get_ports $CPU_CLOCK\]\n"
    read_xdc -mode out_of_context $xdc

    synth_design -top $CPU_TOP -part $PART -mode out_of_context

    report_utilization                -file "$OUT_DIR/utilization.rpt"
    report_utilization -hierarchical  -file "$OUT_DIR/utilization_hier.rpt"
    report_timing_summary             -file "$OUT_DIR/timing_summary.rpt"
    write_checkpoint -force           "$OUT_DIR/cpu_synth.dcp"
} else {
    set RTL_DIR "$SCRIPT_DIR/src/system"
    set OUT_DIR "$BUILD_DIR/system"
    set IP_ROOT "$BUILD_DIR/ip"
    file mkdir $OUT_DIR

    create_project -in_memory -part $PART
    read_sources $RTL_DIR
    if {[file exists "$RTL_DIR/ip.txt"]} {
        foreach name [split [string trim [read_text "$RTL_DIR/ip.txt"]] "\n"] {
            set name [string trim $name]
            if {$name eq ""} { continue }
            if {$name ne "mig_7series_0"} {
                error "빌드가 생성 방법을 모르는 IP입니다: $name"
            }
            ensure_mig $name $MIG_PRJ $IP_ROOT $PART
        }
    }
    # 보드 핀 제약. System에 없는 장치 핀(HDMI 등)은 포트가 없다는 경고만 낸다.
    read_xdc $XDC_FILE

    set TOP [string trim [read_text "$RTL_DIR/top.txt"]]
    if {$ROM_MEM eq "" || ![file exists $ROM_MEM]} {
        error "부트 ROM 초기값 파일이 없습니다: '$ROM_MEM' (build.sh로 빌드하세요)"
    }
    # $readmemh로 읽는 파일: 부트 ROM(BootRom)과, defines.txt에 적힌 내장 소자의 파일(경로는 RTL_DIR 기준)
    set defines [list "BOOT_ROM_INIT=\"[file normalize $ROM_MEM]\""]
    if {[file exists "$RTL_DIR/defines.txt"]} {
        foreach line [split [string trim [read_text "$RTL_DIR/defines.txt"]] "\n"] {
            set line [string trim $line]
            if {$line eq ""} { continue }
            set eq [string first "=" $line]
            set path [file normalize [file join $RTL_DIR [string range $line [expr {$eq + 1}] end]]]
            lappend defines "[string range $line 0 [expr {$eq - 1}]]=\"$path\""
        }
    }
    synth_design -top $TOP -part $PART -verilog_define $defines
    # 설계 제약(클럭 도메인 관계)은 합성 결과의 인스턴스 핀을 찾으므로 합성 뒤에 읽는다.
    read_xdc "$SCRIPT_DIR/constraints/system.xdc"
    # 디버그 빌드의 JTAG 사용자 체인(BSCANE2, 내장 소자 JtagScan): TCK를 30 MHz 이하 클록으로 정하고 다른 모든 클록과 비동기로 둔다.
    # 상태와 콘솔은 2단 동기화와 토글 핸드셰이크로만 넘긴다(pseudo/debug/jtag.pseudo).
    set jtag_tck {}
    foreach cell [get_cells -quiet -hier -filter {REF_NAME == BSCANE2}] {
        lappend jtag_tck [create_clock -period 33.333 -name "tck_[llength $jtag_tck]" [get_pins $cell/TCK]]
    }
    if {[llength $jtag_tck]} { set_clock_groups -asynchronous -group [get_clocks tck_*] }
    write_checkpoint -force "$OUT_DIR/system_synth.dcp"
    opt_design
    place_design -directive ExtraTimingOpt
    phys_opt_design -directive AggressiveExplore
    route_design -directive Explore
    phys_opt_design
    write_checkpoint -force           "$OUT_DIR/system_routed.dcp"
    report_utilization                -file "$OUT_DIR/utilization.rpt"
    report_utilization -hierarchical  -file "$OUT_DIR/utilization_hier.rpt"
    report_timing_summary             -file "$OUT_DIR/timing_summary.rpt"
    write_bitstream -force            "$OUT_DIR/system.bit"
}

puts "보고서: $OUT_DIR"
