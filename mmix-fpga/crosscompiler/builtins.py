"""Standard structural primitives, independent of MMIX instructions."""
from .model import CompileError
from .typesys import Array, Port, Record

# Primitives whose RTL instantiates third-party Verilog. Paths are relative to the
# mmix-fpga root (the crosscompiler's parent folder) and are listed in sources.f.
EXTERNAL_SOURCES = {
    "IterDivider": (
        "third_party/T-head-Semi_openc906/C906_RTL_FACTORY/gen_rtl/iu/rtl/aq_iu_div.v",
        "third_party/T-head-Semi_openc906/C906_RTL_FACTORY/gen_rtl/iu/rtl/aq_iu_div_shift2_kernel.v",
        "third_party/T-head-Semi_openc906/C906_RTL_FACTORY/gen_rtl/clk/rtl/gated_clk_cell.v",
    ),
    "Hdmi": tuple(f"third_party/hdl-util_hdmi/src/{name}.sv" for name in (
        "hdmi", "tmds_channel", "serializer", "packet_picker", "packet_assembler",
        "audio_clock_regeneration_packet", "audio_info_frame", "audio_sample_packet",
        "auxiliary_video_information_info_frame", "source_product_description_info_frame")),
    # The package comes first; the AXI wrapper (opl3_fpga_v2_0) and I2S output are not used.
    "Opl3": tuple(f"third_party/gtaylormb_opl3_fpga/fpga/modules/{name}" for name in (
        "top_level/pkg/opl3_pkg.sv", "top_level/src/opl3.sv",
        "host_if/src/host_if.sv", "host_if/src/trick_sw_detection.sv",
        "clks/src/clk_div.sv", "clks/src/reset_sync.sv",
        "channels/src/channels.sv", "channels/src/control_operators.sv", "channels/src/dac_prep.sv",
        "operator/src/operator.sv", "operator/src/calc_envelope_shift.sv", "operator/src/calc_phase_inc.sv",
        "operator/src/calc_rhythm_phase.sv", "operator/src/envelope_generator.sv",
        "operator/src/ksl_add_rom.sv", "operator/src/opl3_exp_lut.sv", "operator/src/opl3_log_sine_lut.sv",
        "operator/src/phase_generator.sv", "operator/src/tremolo.sv", "operator/src/vibrato.sv",
        "timers/src/timers.sv", "timers/src/timer.sv",
        "misc/src/afifo.v", "misc/src/edge_detector.sv", "misc/src/leds.sv",
        "misc/src/mem_multi_bank.sv", "misc/src/mem_multi_bank_reset.sv",
        "misc/src/mem_simple_dual_port.sv", "misc/src/mem_simple_dual_port_async_read.sv",
        "misc/src/pipeline_sr.sv", "misc/src/synchronizer.sv")),
    # The core only; its ROM module is replaced by the primitive's own ROM so that the microcode file
    # path comes from the USB_HID_ROM_INIT define (the core's ROM reads a relative path).
    "UsbHidHost": ("third_party/m1nl_usb_hid_host/rtl/usb_hid_host.v",),
}

# 고쳐 쓰는 서드파티 RTL. 서브모듈 원본은 그대로 두고, 변환기가 출력 디렉토리 patched/에 고친 사본을 만들어
# sources.f에 원본 대신 넣는다. 사본 맨 앞에 고친 내용을 적는다(Apache-2.0 4(b)).
# 각 (원래 문자열, 바꿀 문자열)은 원본에 정확히 한 번 나와야 한다.
EXTERNAL_PATCHES = {
    "third_party/m1nl_usb_hid_host/rtl/usb_hid_host.v": (
        "ARC-FTNM: 수신 바이트 strobe(ukpstb)를 bit stuffing으로 끼워 넣은 비트의 샘플에서 내지 않는다.\n"
        "그 샘플은 bitaddr를 늘리지 않으므로, 끼워 넣은 비트가 바이트 경계 바로 뒤에 오면 같은 바이트를 두 번 낸다.",
        (("if (ukprdy && bitaddr[2:0] == 3'b000) begin",
          "if (ukprdy && bitaddr[2:0] == 3'b000 && nrzrxct != 6) begin"),),
    ),
}

# Files that builtin RTL reads with $readmemh, by Verilog define name. Paths are relative to the
# mmix-fpga root; they are listed in defines.txt and the build passes each as a synthesis define.
EXTERNAL_DEFINES = {
    "UsbHidHost": {"USB_HID_ROM_INIT": "third_party/m1nl_usb_hid_host/rom/usb_hid_host_rom.mem"},
}

# Primitives whose generated module is SystemVerilog (.sv): they connect unpacked-array ports.
SYSTEMVERILOG = {"Hdmi", "Opl3"}

# Primitives whose RTL instantiates a Vivado IP generated from a board file, by IP module name.
# The build generates the IP (board/<board>/mig.prj for Mig); the names are listed in ip.txt.
EXTERNAL_IP = {
    "Mig": "mig_7series_0",
}

# AXI4 slave of mig_7series_0 (C0_S_AXI_*): address 30, data 256, ID 4 bits.
MIG_AXI = {
    "read": (("arid", "in", 4), ("araddr", "in", 30), ("arlen", "in", 8), ("arsize", "in", 3),
             ("arburst", "in", 2), ("arlock", "in", 1), ("arcache", "in", 4), ("arprot", "in", 3),
             ("arqos", "in", 4), ("arvalid", "in", 1), ("arready", "out", 1),
             ("rid", "out", 4), ("rdata", "out", 256), ("rresp", "out", 2), ("rlast", "out", 1),
             ("rvalid", "out", 1), ("rready", "in", 1)),
    "write": (("awid", "in", 4), ("awaddr", "in", 30), ("awlen", "in", 8), ("awsize", "in", 3),
              ("awburst", "in", 2), ("awlock", "in", 1), ("awcache", "in", 4), ("awprot", "in", 3),
              ("awqos", "in", 4), ("awvalid", "in", 1), ("awready", "out", 1),
              ("wdata", "in", 256), ("wstrb", "in", 32), ("wlast", "in", 1), ("wvalid", "in", 1),
              ("wready", "out", 1), ("bid", "out", 4), ("bresp", "out", 2), ("bvalid", "out", 1),
              ("bready", "in", 1)),
}

# DDR3 pins of mig_7series_0 (MT41K256M16 x2, 32-bit data).
MIG_DDR3 = (("addr", "out", 15), ("ba", "out", 3), ("ras_n", "out", 1), ("cas_n", "out", 1),
            ("we_n", "out", 1), ("reset_n", "out", 1), ("ck_p", "out", 1), ("ck_n", "out", 1),
            ("cke", "out", 1), ("cs_n", "out", 1), ("dm", "out", 4), ("odt", "out", 1),
            ("dq", "inout", 32), ("dqs_p", "inout", 4), ("dqs_n", "inout", 4))


def identifier(parts):
    # Length-prefixed components are unambiguous, including underscores/digits.
    return "s_" + "_".join(f"{len(str(x))}_{x}" for x in parts)


def interface(spec):
    name, args = spec.name[-1], spec.arguments
    fields = []
    def port(key, direction, width=1):
        fields.append((key, Port(direction, width)))
    if name == "D_FlipFlop":
        port("clock", "in"); port("in", "in"); port("out", "out")
    elif name == "Mux":
        count, width = args
        port("select", "in", max(1, (count - 1).bit_length()))
        fields.append(("option", Array(Port("in", width), count)))
        port("selected", "out", width)
    elif name == "Decoder":
        inputs, outputs = args
        if outputs > 2 ** inputs:
            raise CompileError("Decoder output count exceeds its input range")
        port("in", "in", inputs); port("out", "out", outputs)
    elif name == "TriState":
        width, = args
        port("enable", "in"); port("in", "in", width); port("out", "out", width)
    elif name == "Adder":
        width, = args
        port("a", "in", width); port("b", "in", width); port("c_in", "in")
        port("sum", "out", width); port("c_out", "out")
    elif name == "Multiplier":
        width, = args
        port("a", "in", width); port("b", "in", width); port("signed", "in")
        port("lo", "out", width); port("hi", "out", width)
    elif name == "PipeMultiplier":
        width, stages = args
        if stages < 1:
            raise CompileError("PipeMultiplier needs at least one stage after the product")
        port("clock", "in"); port("a", "in", width); port("b", "in", width); port("signed", "in")
        port("lo", "out", width); port("hi", "out", width)
    elif name == "Divider":
        width, = args
        port("dividend", "in", 2 * width); port("divisor", "in", width)
        port("quotient", "out", width); port("remainder", "out", width)
    elif name == "IterDivider":
        width, = args
        if width != 64:
            raise CompileError("IterDivider (OpenC906 aq_iu_div) is 64 bits wide")
        port("clock", "in"); port("reset", "in"); port("start", "in")
        port("signed", "in"); port("remainder", "in")
        port("dividend", "in", width); port("divisor", "in", width)
        port("idle", "out"); port("done", "out"); port("result", "out", width)
    elif name == "SyncRam":
        depth, width, lanes = args
        if depth < 2 or depth & (depth - 1):
            raise CompileError("SyncRam depth must be a power of two, at least 2")
        if width < 1 or lanes < 1 or width % lanes:
            raise CompileError("SyncRam width must be a positive multiple of its write lane count")
        address = (depth - 1).bit_length()
        port("clock", "in")
        port("w_en", "in", lanes); port("w_addr", "in", address); port("w_data", "in", width)
        port("r_en", "in"); port("r_addr", "in", address); port("r_data", "out", width)
    elif name == "Mig":
        if args:
            raise CompileError("Mig takes no generic arguments")
        port("sys_clk", "in"); port("reset_n", "in")
        port("ui_clk", "out"); port("ui_reset", "out"); port("mmcm_locked", "out")
        port("calibrated", "out"); port("aresetn", "in")
        channels = tuple((side, Record(tuple((key, Port(direction, width)) for key, direction, width in leaves)))
                         for side, leaves in MIG_AXI.items())
        fields.append(("axi", Record(channels)))
        fields.append(("ddr3", Record(tuple((key, Port(direction, width)) for key, direction, width in MIG_DDR3))))
    elif name == "Hdmi":
        if args:
            raise CompileError("Hdmi takes no generic arguments")
        port("clock", "in"); port("clock_x5", "in"); port("audio_clock", "in"); port("reset", "in")
        port("rgb", "in", 24); port("audio_left", "in", 16); port("audio_right", "in", 16)
        port("tmds", "out", 3); port("tmds_clock", "out"); port("cx", "out", 10); port("cy", "out", 10)
    elif name == "PixelClock":
        if args:
            raise CompileError("PixelClock takes no generic arguments")
        port("in", "in"); port("reset", "in")
        port("pixel", "out"); port("pixel_x5", "out"); port("opl", "out"); port("locked", "out")
    elif name == "BootRom":
        depth, width = args
        if depth < 2 or depth & (depth - 1):
            raise CompileError("BootRom depth must be a power of two, at least 2")
        port("clock", "in"); port("r_en", "in"); port("r_addr", "in", (depth - 1).bit_length())
        port("r_data", "out", width)
    elif name == "Opl3":
        if args:
            raise CompileError("Opl3 takes no generic arguments")
        port("clock", "in"); port("host_clock", "in"); port("host_reset_n", "in")
        port("write", "in"); port("address", "in", 2); port("data", "in", 8)
        port("sample_valid", "out"); port("sample_l", "out", 16); port("sample_r", "out", 16)
    elif name == "DiffOut":
        if args:
            raise CompileError("DiffOut takes no generic arguments")
        port("in", "in"); port("p", "out"); port("n", "out")
    elif name == "DiffClockIn":
        if args:
            raise CompileError("DiffClockIn takes no generic arguments")
        port("p", "in"); port("n", "in"); port("out", "out")
    elif name == "JtagScan":
        chain, = args
        if chain not in (1, 2, 3, 4):
            raise CompileError("JtagScan chain must be 1, 2, 3 or 4 (USER1..USER4)")
        port("tck", "out"); port("tdi", "out"); port("sel", "out"); port("capture", "out")
        port("shift", "out"); port("update", "out"); port("reset", "out"); port("tdo", "in")
    elif name == "UsbClock":
        if args:
            raise CompileError("UsbClock takes no generic arguments")
        port("in", "in"); port("reset", "in"); port("out", "out"); port("locked", "out")
    elif name == "UsbHidHost":
        if args:
            raise CompileError("UsbHidHost takes no generic arguments")
        port("clock", "in"); port("reset", "in"); port("dp", "inout"); port("dm", "inout")
        port("typ", "out", 2); port("report_pulse", "out"); port("report", "out", 64)
        port("device", "out", 64); port("connerr", "out"); port("busy", "out"); port("line", "out", 2)
    elif name == "AsyncFifo":
        depth, width, room = args
        if depth < 16 or depth & (depth - 1):
            raise CompileError("AsyncFifo depth must be a power of two, at least 16")
        if room < 5 or depth - room < 7:
            raise CompileError("AsyncFifo room must leave the XPM programmable-full threshold in [7, depth-5]")
        port("write_clock", "in"); port("reset", "in"); port("push", "in"); port("write_data", "in", width)
        port("full", "out"); port("nearly_full", "out"); port("write_busy", "out")
        port("read_clock", "in"); port("pop", "in"); port("read_data", "out", width)
        port("empty", "out"); port("read_busy", "out")
    else:
        raise CompileError(f"Unknown primitive {name}")
    return Record(tuple(fields))


def body(spec):
    name, args = spec.name[-1], spec.arguments
    def p(*path):
        return identifier(("port",) + path)
    if name == "D_FlipFlop":
        return ["reg q;", f"always @(posedge {p('clock')}) q <= {p('in')};", f"assign {p('out')} = q;"]
    if name == "Mux":
        count, width = args
        select_width = max(1, (count - 1).bit_length())
        result = [f"reg [{width - 1}:0] choice;", "always @* begin", f"  case ({p('select')})"]
        result += [f"    {select_width}'d{i}: choice = {p('option', str(i))};" for i in range(count)]
        result += [f"    default: choice = {width}'bx;", "  endcase", "end", f"assign {p('selected')} = choice;"]
        return result
    if name == "Decoder":
        _, outputs = args
        return [f"assign {p('out')} = ((^{p('in')}) === 1'bx) ? {outputs}'bx : ({outputs}'d1 << {p('in')});"]
    if name == "TriState":
        return [f"assign {p('out')} = {p('enable')} ? {p('in')} : {args[0]}'bz;"]
    if name == "Adder":
        return [f"assign {{{p('c_out')}, {p('sum')}}} = {{1'b0, {p('a')}}} + {{1'b0, {p('b')}}} + {{{args[0]}'b0, {p('c_in')}}};"]
    if name == "Multiplier":
        width, = args
        sign_a = "{{%d{%s[%d]}}, %s}" % (width, p("a"), width - 1, p("a"))
        sign_b = "{{%d{%s[%d]}}, %s}" % (width, p("b"), width - 1, p("b"))
        return [f"wire signed [{2 * width - 1}:0] sa = $signed({sign_a});",
                f"wire signed [{2 * width - 1}:0] sb = $signed({sign_b});",
                f"wire [{2 * width - 1}:0] product = {p('signed')} ? $unsigned(sa * sb) : ({{{width}'b0, {p('a')}}} * {{{width}'b0, {p('b')}}});",
                f"assign {{{p('hi')}, {p('lo')}}} = product;"]
    if name == "PipeMultiplier":
        # Input registers, the product, then `stages` registers in one module so that
        # Vivado can absorb them into the DSP48 pipeline (AREG/BREG, MREG, PREG).
        width, stages = args
        sign_a = "{{%d{s_r & a_r[%d]}}, a_r}" % (width, width - 1)
        sign_b = "{{%d{s_r & b_r[%d]}}, b_r}" % (width, width - 1)
        return [f"reg [{width - 1}:0] a_r, b_r;", "reg s_r;",
                f"always @(posedge {p('clock')}) begin a_r <= {p('a')}; b_r <= {p('b')}; s_r <= {p('signed')}; end",
                f"wire signed [{2 * width - 1}:0] sa = $signed({sign_a});",
                f"wire signed [{2 * width - 1}:0] sb = $signed({sign_b});",
                f"wire [{2 * width - 1}:0] product = $unsigned(sa * sb);",
                f"reg [{2 * width - 1}:0] pipe [0:{stages - 1}];",
                "integer k;",
                f"always @(posedge {p('clock')}) begin",
                "  pipe[0] <= product;",
                f"  for (k = 1; k < {stages}; k = k + 1) pipe[k] <= pipe[k-1];",
                "end",
                f"assign {{{p('hi')}, {p('lo')}}} = pipe[{stages - 1}];"]
    if name == "IterDivider":
        # OpenC906 aq_iu_div, unmodified (Apache-2.0). start is accepted only while idle.
        # done is high for one clock with result; the C906 write-back grant is always given.
        # The IP keeps the last operands: asking for the remainder right after the quotient
        # of the same operands finishes in one clock.
        return ["wire [2:0] dbginfo; wire full, wb_dp, ex1_cmplt, ex1_cmplt_dp; wire [5:0] preg;",
                "aq_iu_div ip (",
                "  .cp0_iu_icg_en(1'b1), .cp0_yy_clk_en(1'b1), .pad_yy_icg_scan_en(1'b0),",
                f"  .cpurst_b(~{p('reset')}), .ifu_iu_warm_up({p('reset')}), .forever_cpuclk({p('clock')}),",
                f"  .idu_div_ex1_gateclk_sel({p('start')}), .idu_iu_ex1_div_dp_sel({p('start')}), .idu_iu_ex1_div_sel({p('start')}),",
                f"  .idu_iu_ex1_dst_preg(6'd0), .idu_iu_ex1_func({{17'd0, {p('signed')}, ~{p('remainder')}, 1'b0}}),",
                f"  .idu_iu_ex1_src0({p('dividend')}), .idu_iu_ex1_src1({p('divisor')}),",
                "  .rtu_iu_div_wb_grant(1'b1), .rtu_iu_div_wb_grant_for_full(1'b1),",
                f"  .div_ctrl_no_op({p('idle')}), .div_dbginfo(dbginfo), .iu_idu_div_full(full),",
                f"  .iu_rtu_div_data({p('result')}), .iu_rtu_div_preg(preg), .iu_rtu_div_wb_dp(wb_dp),",
                f"  .iu_rtu_div_wb_vld({p('done')}), .iu_rtu_ex1_div_cmplt(ex1_cmplt), .iu_rtu_ex1_div_cmplt_dp(ex1_cmplt_dp));"]
    if name == "Divider":
        width, = args
        return [f"wire [{2 * width - 1}:0] divisor_ext = {{{width}'b0, {p('divisor')}}};",
                f"wire [{2 * width - 1}:0] quotient_full = ({p('divisor')} == {width}'d0) ? {2 * width}'bx : ({p('dividend')} / divisor_ext);",
                f"wire [{2 * width - 1}:0] remainder_full = ({p('divisor')} == {width}'d0) ? {2 * width}'bx : ({p('dividend')} % divisor_ext);",
                f"assign {p('quotient')} = quotient_full[{width - 1}:0];",
                f"assign {p('remainder')} = remainder_full[{width - 1}:0];"]
    if name == "SyncRam":
        # Vivado block RAM template: one write port with per-lane enables, one registered read port.
        # Read and write in the same always block give read-first (old data) on an address collision.
        depth, width, lanes = args
        lane = width // lanes
        return [f'(* ram_style = "block" *) reg [{width - 1}:0] mem [0:{depth - 1}];',
                f"reg [{width - 1}:0] q;",
                "integer i;",
                "initial begin",
                f"  for (i = 0; i < {depth}; i = i + 1) mem[i] = {width}'d0;",
                f"  q = {width}'d0;",
                "end",
                f"always @(posedge {p('clock')}) begin",
                f"  for (i = 0; i < {lanes}; i = i + 1)",
                f"    if ({p('w_en')}[i]) mem[{p('w_addr')}][i*{lane} +: {lane}] <= {p('w_data')}[i*{lane} +: {lane}];",
                f"  if ({p('r_en')}) q <= mem[{p('r_addr')}];",
                "end",
                f"assign {p('r_data')} = q;"]
    if name == "Mig":
        # Vivado MIG 7 series IP (AXI4 slave, active-low sys_rst). The system clock is "No Buffer":
        # sys_clk is the 200 MHz clock already through the input buffer (DiffClockIn), also the reference clock.
        # Self-refresh/refresh/ZQ requests stay off; the IP's own XADC temperature output is unused.
        result = ["wire app_sr_active, app_ref_ack, app_zq_ack;", "wire [11:0] device_temp;",
                  f"{EXTERNAL_IP['Mig']} ip ("]
        connections = [f"  .ddr3_{key}({p('ddr3', key)})" for key, _, _ in MIG_DDR3]
        connections += [f"  .sys_clk_i({p('sys_clk')})",
                        f"  .sys_rst({p('reset_n')})", "  .device_temp(device_temp)",
                        f"  .ui_clk({p('ui_clk')})", f"  .ui_clk_sync_rst({p('ui_reset')})",
                        f"  .mmcm_locked({p('mmcm_locked')})", f"  .init_calib_complete({p('calibrated')})",
                        f"  .aresetn({p('aresetn')})", "  .app_sr_req(1'b0)", "  .app_ref_req(1'b0)",
                        "  .app_zq_req(1'b0)", "  .app_sr_active(app_sr_active)",
                        "  .app_ref_ack(app_ref_ack)", "  .app_zq_ack(app_zq_ack)"]
        connections += [f"  .s_axi_{key}({p('axi', side, key)})"
                        for side, leaves in MIG_AXI.items() for key, _, _ in leaves]
        result += [line + ("," if index + 1 < len(connections) else "") for index, line in enumerate(connections)]
        return result + [");"]
    if name == "Hdmi":
        # hdl-util/hdmi, unmodified (Apache-2.0): 640x480 at 60 Hz (CTA-861 VIDEO_ID_CODE 1),
        # HDMI with audio, 44.1 kHz 16-bit stereo. cx/cy are the coordinates of the pixel `rgb`
        # must carry in the same clock; the active area is cx < 640, cy < 480. rgb is {R, G, B}.
        return ["wire [15:0] audio_word [1:0];",
                f"assign audio_word[0] = {p('audio_left')};",
                f"assign audio_word[1] = {p('audio_right')};",
                "wire [9:0] frame_width, frame_height, screen_width, screen_height;",
                "hdmi #(.VIDEO_ID_CODE(1), .VIDEO_REFRESH_RATE(60.0), .AUDIO_RATE(44100), .AUDIO_BIT_WIDTH(16)) ip (",
                f"  .clk_pixel_x5({p('clock_x5')}), .clk_pixel({p('clock')}), .clk_audio({p('audio_clock')}),",
                f"  .reset({p('reset')}), .rgb({p('rgb')}), .audio_sample_word(audio_word),",
                f"  .tmds({p('tmds')}), .tmds_clock({p('tmds_clock')}), .cx({p('cx')}), .cy({p('cy')}),",
                "  .frame_width(frame_width), .frame_height(frame_height),",
                "  .screen_width(screen_width), .screen_height(screen_height));"]
    if name == "PixelClock":
        # 7 series MMCM from a 100 MHz input: VCO 100/10*63 = 630 MHz.
        # CLKOUT0 (fractional) opl 630/49.5 = 12.727 MHz, the OPL3 core's CLK_FREQ (49.716 kHz samples);
        # CLKOUT1 pixel 630/25 = 25.2 MHz (640x480 at 60 Hz); CLKOUT2 pixel_x5 630/5 = 126 MHz for TMDS.
        return ["wire feedback, opl_raw, pixel_raw, pixel_x5_raw;",
                "MMCME2_BASE #(.CLKIN1_PERIOD(10.0), .DIVCLK_DIVIDE(10), .CLKFBOUT_MULT_F(63.0),",
                "              .CLKOUT0_DIVIDE_F(49.5), .CLKOUT1_DIVIDE(25), .CLKOUT2_DIVIDE(5)) mmcm (",
                f"  .CLKIN1({p('in')}), .RST({p('reset')}), .PWRDWN(1'b0), .CLKFBIN(feedback), .CLKFBOUT(feedback),",
                f"  .CLKOUT0(opl_raw), .CLKOUT1(pixel_raw), .CLKOUT2(pixel_x5_raw), .LOCKED({p('locked')}));",
                f"BUFG opl_buffer (.I(opl_raw), .O({p('opl')}));",
                f"BUFG pixel_x5_buffer (.I(pixel_x5_raw), .O({p('pixel_x5')}));",
                f"BUFG pixel_buffer (.I(pixel_raw), .O({p('pixel')}));"]
    if name == "BootRom":
        # Block RAM ROM with one registered read port. Its contents are the hex file named by the
        # BOOT_ROM_INIT Verilog define (one width-bit word per line, $readmemh), which the build passes
        # to synthesis; without the define the ROM is all zero.
        depth, width = args
        return [f'(* rom_style = "block" *) reg [{width - 1}:0] mem [0:{depth - 1}];',
                f"reg [{width - 1}:0] q;",
                "integer i;",
                "initial begin",
                f"  for (i = 0; i < {depth}; i = i + 1) mem[i] = {width}'d0;",
                "`ifdef BOOT_ROM_INIT",
                "  $readmemh(`BOOT_ROM_INIT, mem);",
                "`endif",
                f"  q = {width}'d0;",
                "end",
                f"always @(posedge {p('clock')}) if ({p('r_en')}) q <= mem[{p('r_addr')}];",
                f"assign {p('r_data')} = q;"]
    if name == "Opl3":
        # gtaylormb/opl3_fpga, unmodified (LGPL-3.0), package defaults: clock must be 12.727 MHz
        # (CLK_FREQ), giving 49.716 kHz samples. A one-clock `write` on host_clock queues {address, data}
        # in the core's own CDC FIFO; address[0]=0 latches a register address, 1 writes data, address[1]
        # is the bank. sample_l/r are the 16-bit channel sums (the core's 24-bit DAC words >> 5),
        # valid on `clock` and held until the next sample_valid pulse.
        return ["wire [23:0] dac_l, dac_r;", "wire [7:0] dout;", "wire [3:0] led;", "wire irq_n;",
                "opl3 ip (",
                f"  .clk({p('clock')}), .clk_host({p('host_clock')}), .clk_dac(1'b0), .ic_n({p('host_reset_n')}),",
                f"  .cs_n(~{p('write')}), .rd_n(1'b1), .wr_n(~{p('write')}), .address({p('address')}), .din({p('data')}),",
                f"  .dout(dout), .sample_valid({p('sample_valid')}), .sample_l(dac_l), .sample_r(dac_r),",
                "  .led(led), .irq_n(irq_n));",
                f"assign {p('sample_l')} = dac_l[20:5];",
                f"assign {p('sample_r')} = dac_r[20:5];"]
    if name == "DiffOut":
        # Differential output buffer; the I/O standard comes from the pin constraints.
        return [f"OBUFDS buffer (.I({p('in')}), .O({p('p')}), .OB({p('n')}));"]
    if name == "DiffClockIn":
        # Differential clock input buffer and global buffer; the I/O standard comes from the pin constraints.
        return ["wire buffered;",
                f"IBUFDS input_buffer (.I({p('p')}), .IB({p('n')}), .O(buffered));",
                f"BUFG global_buffer (.I(buffered), .O({p('out')}));"]
    if name == "JtagScan":
        # 7 series BSCANE2 user scan chain (USER1..USER4). tck goes through a global buffer and clocks the
        # chain's shift logic; tdo is sampled by the TAP on the falling edge of tck.
        chain, = args
        return ["wire tck_raw;",
                f"BSCANE2 #(.JTAG_CHAIN({chain})) bscan (",
                f"  .CAPTURE({p('capture')}), .DRCK(), .RESET({p('reset')}), .RUNTEST(), .SEL({p('sel')}),",
                f"  .SHIFT({p('shift')}), .TCK(tck_raw), .TDI({p('tdi')}), .TMS(), .UPDATE({p('update')}), .TDO({p('tdo')}));",
                f"BUFG tck_buffer (.I(tck_raw), .O({p('tck')}));"]
    if name == "UsbClock":
        # 7 series PLL from the 200 MHz system clock: VCO 200*6 = 1200 MHz, CLKOUT0 1200/100 = 12 MHz
        # for the low-speed USB HID host.
        return ["wire feedback, usb_raw;",
                "PLLE2_BASE #(.CLKIN1_PERIOD(5.0), .DIVCLK_DIVIDE(1), .CLKFBOUT_MULT(6), .CLKOUT0_DIVIDE(100)) usb_pll (",
                f"  .CLKIN1({p('in')}), .RST({p('reset')}), .PWRDWN(1'b0), .CLKFBIN(feedback), .CLKFBOUT(feedback),",
                f"  .CLKOUT0(usb_raw), .CLKOUT1(), .CLKOUT2(), .CLKOUT3(), .CLKOUT4(), .CLKOUT5(), .LOCKED({p('locked')}));",
                f"BUFG usb_buffer (.I(usb_raw), .O({p('out')}));"]
    if name == "UsbHidHost":
        # m1nl/usb_hid_host (Apache-2.0) with the EXTERNAL_PATCHES fix, low-speed only (FULL_SPEED=0) on a 12 MHz clock.
        # report is the last HID report (first byte in [7:0]) and device the enumeration registers
        # (VID, PID, interface class/subclass/protocol); both are valid on the report_pulse clock.
        # typ: 0 none, 1 keyboard, 2 mouse, 3 gamepad. dp/dm are the D+/D- pins through IOBUFs.
        # line is the pin input value ([0] D+, [1] D-), not synchronized.
        return ["wire dp_i, dm_i, dp_o, dm_o, oe;",
                f"assign {p('line')} = {{dm_i, dp_i}};",
                "wire [9:0] rom_addr; wire rom_en; reg [3:0] rom_dout;",
                "reg [3:0] rom [0:1023];",
                "integer i;",
                "initial begin",
                "  for (i = 0; i < 1024; i = i + 1) rom[i] = 4'd0;",
                "`ifdef USB_HID_ROM_INIT",
                "  $readmemh(`USB_HID_ROM_INIT, rom);",
                "`endif",
                "  rom_dout = 4'd0;",
                "end",
                f"always @(posedge {p('clock')}) if (rom_en) rom_dout <= rom[rom_addr];",
                f"IOBUF dp_buffer (.IO({p('dp')}), .I(dp_o), .O(dp_i), .T(~oe));",
                f"IOBUF dm_buffer (.IO({p('dm')}), .I(dm_o), .O(dm_i), .T(~oe));",
                "wire [7:0] key_modifiers, key_0, key_1, key_2, key_3, key_4, key_5;",
                "wire [2:0] mouse_btn; wire [7:0] mouse_dx, mouse_dy;",
                "wire game_l, game_r, game_u, game_d, game_a, game_b, game_x, game_y, game_sel, game_sta;",
                "wire [3:0] game_extra;",
                "usb_hid_host #(.FULL_SPEED(0), .KEYBOARD_SUPPORT(1), .MOUSE_SUPPORT(1), .GAME_SUPPORT(1)) ip (",
                f"  .clk({p('clock')}), .reset({p('reset')}), .cs(1'b1),",
                "  .usb_dm_i(dm_i), .usb_dp_i(dp_i), .usb_dm_o(dm_o), .usb_dp_o(dp_o), .usb_oe(oe),",
                f"  .typ({p('typ')}), .full_report({p('report_pulse')}), .connerr({p('connerr')}), .busy({p('busy')}),",
                "  .key_modifiers(key_modifiers), .key_0(key_0), .key_1(key_1), .key_2(key_2), .key_3(key_3),",
                "  .key_4(key_4), .key_5(key_5), .mouse_btn(mouse_btn), .mouse_dx(mouse_dx), .mouse_dy(mouse_dy),",
                "  .game_l(game_l), .game_r(game_r), .game_u(game_u), .game_d(game_d), .game_a(game_a),",
                "  .game_b(game_b), .game_x(game_x), .game_y(game_y), .game_sel(game_sel), .game_sta(game_sta),",
                f"  .game_extra(game_extra), .dbg_hid_report({p('report')}), .dbg_hid_regs({p('device')}),",
                "  .rom_addr(rom_addr), .rom_dout(rom_dout), .rom_en(rom_en));"]
    if name == "AsyncFifo":
        # Vivado XPM dual-clock FIFO, first-word fall-through: read_data is the head while not empty.
        # reset is in the write clock domain; do not push while write_busy or pop while read_busy.
        # nearly_full is high while `room` or fewer entries are free (XPM prog_full).
        depth, width, room = args
        return ["wire [0:0] wr_count, rd_count;",
                "wire overflow, underflow, almost_full, almost_empty, wr_ack, data_valid, prog_empty, sbiterr, dbiterr;",
                f"xpm_fifo_async #(.FIFO_MEMORY_TYPE(\"block\"), .FIFO_WRITE_DEPTH({depth}),",
                f"  .WRITE_DATA_WIDTH({width}), .READ_DATA_WIDTH({width}), .READ_MODE(\"fwft\"), .FIFO_READ_LATENCY(0),",
                f"  .PROG_FULL_THRESH({depth - room}), .PROG_EMPTY_THRESH(10), .CDC_SYNC_STAGES(2),",
                "  .WR_DATA_COUNT_WIDTH(1), .RD_DATA_COUNT_WIDTH(1), .USE_ADV_FEATURES(\"0002\"),",
                "  .DOUT_RESET_VALUE(\"0\"), .ECC_MODE(\"no_ecc\"), .RELATED_CLOCKS(0), .SIM_ASSERT_CHK(0)) ip (",
                f"  .sleep(1'b0), .rst({p('reset')}), .wr_clk({p('write_clock')}), .wr_en({p('push')}),",
                f"  .din({p('write_data')}), .full({p('full')}), .prog_full({p('nearly_full')}),",
                f"  .wr_rst_busy({p('write_busy')}), .wr_data_count(wr_count), .overflow(overflow),",
                "  .almost_full(almost_full), .wr_ack(wr_ack),",
                f"  .rd_clk({p('read_clock')}), .rd_en({p('pop')}), .dout({p('read_data')}), .empty({p('empty')}),",
                f"  .rd_rst_busy({p('read_busy')}), .rd_data_count(rd_count), .underflow(underflow),",
                "  .almost_empty(almost_empty), .data_valid(data_valid), .prog_empty(prog_empty),",
                "  .injectsbiterr(1'b0), .injectdbiterr(1'b0), .sbiterr(sbiterr), .dbiterr(dbiterr));"]
    raise CompileError(f"No backend for primitive {name}")
