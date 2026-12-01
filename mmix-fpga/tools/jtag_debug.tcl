# 디버그 빌드(보드 기능 jtag_debug)의 JTAG 사용자 체인을 읽는다. 배치는 pseudo/debug/jtag.pseudo를 따른다.
#   vivado -mode batch -nojournal -nolog -source tools/jtag_debug.tcl -tclargs status
#   vivado -mode batch -nojournal -nolog -source tools/jtag_debug.tcl -tclargs console
# status : USER1(상태 1024비트)을 읽어 정지 PC, 폴트 원인, 마지막 MMIO 오류 주소, USB HID 상태, OPL3 경로 횟수를 보인다.
# opl    : OPL3 경로 횟수와 OPL 레지스터 사본 512바이트(쓴 값)를 출력한다.
# capture: 오디오 파형 캡처를 새로 시작해 audio_tick 1024번의 {OPL L, 효과음 L, 최종 L}을 줄마다 출력한다.
# console: USER2(콘솔)를 비워질 때까지 읽어 글자를 그대로 낸다. 읽은 바이트는 버퍼에서 빠진다.
# trace  : 폴트 직전 최대 256개의 제어 흐름 기록을 오래된 순서로 출력한다.
# press-a: 게임패드 A를 한 번 누른다. repro: A를 누른 뒤 상태와 기록을 출력한다.
# 비트스트림을 올리는 JTAG 연결을 쓰므로, 읽는 동안에는 다시 올릴 수 없다.

set mode [lindex $argv 0]
if {$mode ni {status console trace press-a repro opl capture}} {
    puts "사용법: -tclargs status | console | trace | press-a | repro | opl | capture"
    exit 1
}

open_hw_manager
connect_hw_server -allow_non_jtag
open_hw_target -jtag_mode on
run_state_hw_jtag RESET
run_state_hw_jtag IDLE

# 7 series IR은 6비트. USER1 = 0x02, USER2 = 0x03. scan_dr_hw_jtag의 TDO 값은 처음 나온 비트가 최하위다.
proc user_dr {ir bits {tdi 0}} {
    scan_ir_hw_jtag 6 -tdi $ir
    return [expr "0x[scan_dr_hw_jtag $bits -tdi [format %X $tdi]]"]
}
# USER1 상태 길이(pseudo/debug/jtag.pseudo)
set STATUS_BITS 1536
proc signed16 {v} { return [expr {$v >= 0x8000 ? $v - 0x10000 : $v}] }
proc field {value low width} {
    return [expr {($value >> $low) & ((1 << $width) - 1)}]
}
proc hex64 {value} {
    return [format "%08X%08X" [field $value 32 32] [field $value 0 32]]
}

proc print_opl_counts {s} {
    if {[field $s 600 8] != 0x4F} {
        puts [format "OPL 표시 0x%02X가 0x4F가 아니다. OPL 관찰이 없는 비트스트림이다" [field $s 600 8]]
        return 0
    }
    puts [format "OPL 쓰기         addr %d   data %d   마지막 레지스터 %03X = %02X" \
        [field $s 512 32] [field $s 544 32] [field $s 576 9] [field $s 585 8]]
    puts [format "OPL 샘플         코어 %d (0 아님 %d)   믹서 받음 %d (0 아님 %d)   믹서 출력 0 아님 %d" \
        [field $s 608 32] [field $s 640 32] [field $s 672 32] [field $s 704 32] [field $s 736 32]]
    return 1
}

proc print_audio {s} {
    if {[field $s 1152 8] != 0x41} {
        puts [format "오디오 표시 0x%02X가 0x41이 아니다. 오디오 관찰이 없는 비트스트림이다" [field $s 1152 8]]
        return
    }
    puts [format "오디오 최대 |L|  OPL 코어 %d (R %d)   믹서의 OPL %d   효과음 %d   최종 %d   포화 tick %d" \
        [field $s 1024 16] [field $s 1040 16] [field $s 1056 16] [field $s 1072 16] [field $s 1088 16] [field $s 1104 32]]
}

proc print_capture {} {
    global STATUS_BITS
    # [12]=1로 캡처를 다시 시작한다. 1024 tick(약 23 ms)이 지나면 끝남 비트가 켜진다
    user_dr 02 $STATUS_BITS [expr {1 << 12}]
    for {set attempt 0} {$attempt < 100} {incr attempt} {
        after 10
        if {[field [user_dr 02 $STATUS_BITS] 1144 1]} { break }
    }
    if {![field [user_dr 02 $STATUS_BITS] 1144 1]} { puts "캡처가 끝나지 않았다(audio_tick이 없다)"; return }
    puts "tick OPL 효과음 최종"
    for {set row 0} {$row < 256} {incr row} {
        user_dr 02 $STATUS_BITS [expr {$row << 4}]
        after 1
        set s [user_dr 02 $STATUS_BITS [expr {$row << 4}]]
        if {[field $s 1136 8] != $row} { puts "줄 $row 를 고르지 못했다"; continue }
        for {set k 0} {$k < 4} {incr k} {
            set base [expr {1160 + 48 * $k}]
            puts [format "%d %d %d %d" [expr {$row * 4 + $k}] [signed16 [field $s $base 16]] \
                [signed16 [field $s [expr {$base + 16}] 16]] [signed16 [field $s [expr {$base + 32}] 16]]]
        }
    }
}

proc print_opl {} {
    global STATUS_BITS
    if {![print_opl_counts [user_dr 02 $STATUS_BITS]]} { return }
    # 줄 번호를 밀어 넣은 Update-DR 뒤 사본 RAM 읽기와 동기화를 기다린 다음 Capture-DR로 읽는다
    puts "OPL 레지스터 사본 (번호: 값 32개)"
    for {set row 0} {$row < 16} {incr row} {
        user_dr 02 $STATUS_BITS $row
        after 1
        set s [user_dr 02 $STATUS_BITS $row]
        if {[field $s 596 4] != $row} { puts "줄 $row 를 고르지 못했다"; continue }
        set line ""
        for {set k 0} {$k < 32} {incr k} { append line [format "%02X " [field $s [expr {768 + 8 * $k}] 8]] }
        puts [format "%03X: %s" [expr {$row * 32}] $line]
    }
}

proc print_status {} {
    global STATUS_BITS
    set s [user_dr 02 $STATUS_BITS]
    if {[field $s 248 8] != 0x4D} {
        puts [format "표시 0x%02X가 0x4D가 아니다. jtag_debug가 없는 비트스트림이거나 읽기가 어긋났다" [field $s 248 8]]
    }
    set pc [field $s 0 64]
    set where [expr {$pc >= (1 << 48) && $pc < (1 << 48) + (1 << 16) ? "부트 ROM" : ($pc < (1 << 30) ? "RAM" : "그 밖")}]
    puts "정지 PC          0x[hex64 $pc] ($where)"
    puts [format "에러 코드        %04X   폴트 %d   CPU fault %d   fault_reason %03b" \
        [field $s 64 16] [field $s 80 1] [field $s 81 1] [field $s 82 3]]
    puts [format "타임아웃         MMIO %d   AXI %d" [field $s 85 1] [field $s 86 1]]
    if {[field $s 87 1]} {
        puts [format "마지막 MMIO 오류 0x%s (블록 %d, %s)" [string range [hex64 [field $s 88 48]] 4 end] [field $s 100 16] \
            [expr {[field $s 136 1] ? "쓰기" : "읽기"}]]
    } else {
        puts "마지막 MMIO 오류 없음"
    }
    puts [format "콘솔             %d바이트 쌓임%s" [field $s 137 12] [expr {[field $s 152 1] ? ", 넘쳐 버린 적 있음" : ""}]]
    puts [format "HDMI 프레임      요청 %d   반영 %d" [field $s 160 32] [field $s 192 32]]
    if {[field $s 504 8] != 0x55} {
        puts [format "USB 표시 0x%02X가 0x55가 아니다. USB 관찰이 없는 비트스트림이다" [field $s 504 8]]
    } else {
        set types {없음 키보드 마우스 게임패드}
        puts [format "USB 상태         종류 %s   오류 %d   동작 중 %d   D+ %d   D- %d" \
            [lindex $types [field $s 256 2]] [field $s 258 1] [field $s 259 1] [field $s 260 1] [field $s 261 1]]
        puts [format "USB 횟수         리포트 %d   오류 %d" [field $s 264 16] [field $s 280 16]]
        set report ""
        for {set i 0} {$i < 8} {incr i} { append report [format "%02X " [field $s [expr {296 + 8 * $i}] 8]] }
        puts "USB 리포트       $report"
        puts [format "USB 장치         VID %04X  PID %04X  class %02X  subclass %02X  protocol %02X" \
            [field $s 360 16] [field $s 376 16] [field $s 392 8] [field $s 400 8] [field $s 408 8]]
    }
    print_opl_counts $s
    print_audio $s
    return [field $s 80 1]
}

proc trace_scan {index} {
    return [expr "0x[scan_dr_hw_jtag 176 -tdi [format %02X $index]]"]
}

proc print_trace {} {
    scan_ir_hw_jtag 6 -tdi 22
    set meta [trace_scan 0]
    if {[field $meta 170 6] != 0x2E} {
        error "USER3에서 분기 기록 식별값을 읽지 못했습니다."
    }
    if {![field $meta 169 1]} {
        puts "폴트가 감지되면 분기 기록이 고정됩니다."
        return
    }
    set next [field $meta 160 8]
    set wrapped [field $meta 168 1]
    set start [expr {$wrapped ? $next : 0}]
    set count [expr {$wrapped ? 256 : $next}]
    puts "출발 PC          명령어    목적지"
    trace_scan $start
    for {set row 0} {$row < $count} {incr row} {
        # 주소가 CPU 클록의 동기화기와 RAM을 지날 시간을 준다.
        after 1
        set entry [trace_scan [expr {($start + $row + 1) & 255}]]
        puts [format "%s %08X %s" [hex64 [field $entry 0 64]] [field $entry 64 32] [hex64 [field $entry 96 64]]]
    }
}

proc press_a {} {
    scan_ir_hw_jtag 6 -tdi 23
    scan_dr_hw_jtag 1 -tdi 1
}

if {$mode eq "status"} {
    print_status
} elseif {$mode eq "trace"} {
    print_trace
} elseif {$mode eq "opl"} {
    print_opl
} elseif {$mode eq "capture"} {
    print_capture
} elseif {$mode eq "press-a"} {
    press_a
} elseif {$mode eq "repro"} {
    if {[print_status]} {
        error "A 입력 전에 보드가 이미 폴트 상태입니다."
    }
    press_a
    for {set attempt 0} {$attempt < 15} {incr attempt} {
        after 1000
        if {[field [user_dr 02 $STATUS_BITS] 80 1]} { break }
    }
    print_status
    print_trace
} else {
    scan_ir_hw_jtag 6 -tdi 03
    set text ""
    for {set i 0} {$i < 4096} {incr i} {
        set v [expr "0x[scan_dr_hw_jtag 9 -tdi 0]"]
        if {!($v & 1)} { break }
        append text [format %c [expr {($v >> 1) & 0xFF}]]
    }
    puts -nonewline $text
    if {$text eq ""} { puts "(콘솔 비어 있음)" }
}

close_hw_target
