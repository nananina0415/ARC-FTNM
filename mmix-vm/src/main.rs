//! mmix-vm: 흉내 내는 보드에서 BIOS ROM부터 실행한다.
//! 사용법: mmix-vm --rom <rom.bin> [--sd <디스크 이미지>] [--max 명령수] [--ppm <파일>] [--headless] [--kiosk] [--scale 1|2|4]
//!   --ppm: 끝날 때 화면(640×480)을 PPM 파일로 저장한다
//!   --headless: 창·입력·소리 없이 돈다(화면 기능 없이 빌드하면 늘 이렇다)
//!   --kiosk: 창 대신 Linux DRM/KMS 화면과 evdev 입력(kiosk 기능)
//!   --scale: 창 배율
//!   --input-script: 줄마다 "<명령 수> [버튼...]". 실행한 명령 수가 그 수에 이르면 USB 조이스틱 입력을 그 버튼들로 바꾼다
//!                   (버튼: a b c d w x y z p m left right up down, 없으면 모두 뗌. #부터는 주석). 측정용 재현 입력이다
//!   --stats: 끝날 때 <접두어>.txt(요약)와 <접두어>.pcs(게스트 PC 표본)를 쓴다(stats 기능으로 빌드했을 때)
//!   --no-jit: 블록 번역(JIT) 없이 해석기만 쓴다
//! 종료 코드: 꺼짐·HALT·명령 수 한도는 0, 폴트는 오류 코드의 종류(1 CPU, 2 보드, 3 BIOS, 4 커널, 5 알 수 없음),
//! 인자·파일 오류는 64. 폴트의 전체 코드와 설명은 표준 오류로 낸다.

use mmix_vm::board;
use mmix_vm::cpu::Fault;
use mmix_vm::cpu::bus::Bus;
use mmix_vm::cpu::disasm::disasm;
use mmix_vm::cpu::special::{RJ, RW, RX};
use mmix_vm::host::Shared;
use mmix_vm::machine::rom::BootRom;
use mmix_vm::machine::{End, Machine, fault, hdmi};
use std::process::exit;
use std::sync::Arc;
use std::sync::atomic::Ordering;

/// 인자·파일 오류의 종료 코드(폴트 종류 1~5와 겹치지 않게)
const EXIT_USAGE: i32 = 64;

fn usage() -> ! {
    eprintln!(
        "사용법: mmix-vm --rom <rom.bin> [--sd <디스크 이미지>] [--max 명령수] [--ppm <파일>] [--headless] [--kiosk] \
         [--scale 1|2|4] [--input-script <파일>] [--stats <접두어>] [--no-jit]"
    );
    exit(EXIT_USAGE);
}

/// 입력 스크립트 파일을 (명령 수, 입력 비트) 목록으로 읽는다
fn read_input_script(path: &str) -> Vec<(u64, u32)> {
    use mmix_vm::host::input;
    let text = std::fs::read_to_string(path).unwrap_or_else(|e| {
        eprintln!("{path}: {e}");
        exit(EXIT_USAGE);
    });
    let mut script = Vec::new();
    for (i, line) in text.lines().enumerate() {
        let line = line.split('#').next().unwrap_or("").trim();
        if line.is_empty() {
            continue;
        }
        let mut words = line.split_whitespace();
        let at = words.next().and_then(|w| w.replace('_', "").parse().ok()).unwrap_or_else(|| {
            eprintln!("{path}:{}: 명령 수가 없다", i + 1);
            exit(EXIT_USAGE);
        });
        let mut bits = 0;
        for w in words {
            bits |= match w {
                "a" => input::A,
                "b" => input::B,
                "c" => input::C,
                "d" => input::D,
                "w" => input::W,
                "x" => input::X,
                "y" => input::Y,
                "z" => input::Z,
                "p" => input::P,
                "m" => input::M,
                "left" => input::LEFT,
                "right" => input::RIGHT,
                "up" => input::UP,
                "down" => input::DOWN,
                _ => {
                    eprintln!("{path}:{}: 모르는 버튼 {w}", i + 1);
                    exit(EXIT_USAGE);
                }
            };
        }
        script.push((at, bits));
    }
    script
}

/// `loc`의 명령과 그 어셈블리(읽을 수 없으면 그렇다고)
fn instruction_at(m: &mut Machine, loc: u64) -> String {
    match m.bus.fetch(loc & !3) {
        Ok(inst) => format!("#{inst:08x} {}", disasm(loc, inst)),
        Err(_) => "(읽을 수 없는 주소)".to_string(),
    }
}

/// 폴트를 표준 오류에 자세히 낸다
fn report_fault(m: &mut Machine, code: u16, cpu: Option<Fault>) {
    eprintln!("mmix-vm: 폴트 #{code:04x} — {}", fault::describe(code));
    match cpu {
        Some(Fault::Fetch { loc }) => eprintln!("  명령을 읽지 못한 주소: #{loc:x}"),
        Some(Fault::Memory { loc, addr }) => {
            eprintln!("  접근하지 못한 주소: #{addr:x}");
            eprintln!("  명령 #{loc:x}: {}", instruction_at(m, loc));
        }
        Some(Fault::Illegal { loc, inst }) => {
            eprintln!("  명령 #{loc:x}: #{inst:08x} {}", disasm(loc, inst));
        }
        None => {
            // 소프트웨어가 시스템 제어 FAULT에 썼다. 그 store 명령은 PC 바로 앞이다
            let loc = m.cpu.pc.wrapping_sub(4);
            eprintln!("  FAULT를 쓴 명령 #{loc:x}: {}", instruction_at(m, loc));
            if code >> 12 == 3 {
                eprintln!("  BIOS 오류 번호($255): {}", m.cpu.g[255]);
            }
        }
    }
    eprintln!("  다음 PC #{:x}, rJ #{:x}, rW #{:x}, rX #{:x}", m.cpu.pc, m.cpu.g[RJ], m.cpu.g[RW], m.cpu.g[RX]);
    eprintln!("  종료 코드 {} (오류 종류)", fault::kind(code));
}

fn main() {
    let mut rom_path = None;
    let mut sd_path = None;
    let mut ppm_path = None;
    let mut limit = None;
    let mut headless = !cfg!(any(feature = "desktop", feature = "kiosk"));
    let mut kiosk = false;
    let mut scale = 1usize;
    let mut script_path = None;
    let mut stats_prefix = None;
    let mut no_jit = false;
    let mut args = std::env::args().skip(1);
    while let Some(a) = args.next() {
        match a.as_str() {
            "--rom" => rom_path = Some(args.next().unwrap_or_else(|| usage())),
            "--sd" => sd_path = Some(args.next().unwrap_or_else(|| usage())),
            "--ppm" => ppm_path = Some(args.next().unwrap_or_else(|| usage())),
            "--max" => limit = Some(args.next().and_then(|v| v.parse().ok()).unwrap_or_else(|| usage())),
            "--headless" => headless = true,
            "--kiosk" => kiosk = true,
            "--scale" => scale = args.next().and_then(|v| v.parse().ok()).unwrap_or_else(|| usage()),
            "--input-script" => script_path = Some(args.next().unwrap_or_else(|| usage())),
            "--stats" => stats_prefix = Some(args.next().unwrap_or_else(|| usage())),
            "--no-jit" => no_jit = true,
            _ => usage(),
        }
    }
    if stats_prefix.is_some() && !cfg!(feature = "stats") {
        eprintln!("mmix-vm: --stats는 stats 기능으로 빌드해야 쓸 수 있다(cargo build --features stats)");
        exit(EXIT_USAGE);
    }
    let rom_path = rom_path.unwrap_or_else(|| usage());
    let image = std::fs::read(&rom_path).unwrap_or_else(|e| {
        eprintln!("{rom_path}: {e}");
        exit(EXIT_USAGE);
    });
    let rom = BootRom::new(&image).unwrap_or_else(|e| {
        eprintln!("{rom_path}: {e}");
        exit(EXIT_USAGE);
    });
    eprintln!("mmix-vm: 보드 {}, RAM {:#x} bytes", board::NAME, board::MEM_SIZE);

    let sd = sd_path.map(|p| {
        std::fs::OpenOptions::new().read(true).write(true).open(&p).unwrap_or_else(|e| {
            eprintln!("{p}: {e}");
            exit(EXIT_USAGE);
        })
    });

    let mut m = Machine::new(rom, sd);
    if no_jit {
        m.cpu.disable_jit();
    }
    if let Some(p) = &script_path {
        m.set_input_script(read_input_script(p));
    }
    let start = std::time::Instant::now();
    let (mut m, end, shared) = if headless {
        let (m, end) = run_headless(m, limit);
        (m, end, None)
    } else {
        run_with_host(m, limit, scale, kiosk)
    };
    let elapsed = start.elapsed();
    let pc = m.cpu.pc;
    let status = match end {
        End::Halt => {
            eprintln!("mmix-vm: HALT (pc #{pc:x})");
            0
        }
        End::Off => 0,
        End::Limit => {
            eprintln!("mmix-vm: 명령 수 한도 (pc #{pc:x})");
            0
        }
        End::CpuFault(f) => {
            let code = fault::cpu_code(&f);
            report_fault(&mut m, code, Some(f));
            fault::kind(code)
        }
        End::Fault(code) => {
            report_fault(&mut m, code, None);
            fault::kind(code)
        }
    };
    if let Some(path) = ppm_path {
        match m.bus.hdmi.snapshot(&m.bus.ram) {
            Some(rgb) => {
                let mut file = format!("P6\n{} {}\n255\n", hdmi::WIDTH, hdmi::HEIGHT).into_bytes();
                file.extend_from_slice(&rgb);
                if let Err(e) = std::fs::write(&path, file) {
                    eprintln!("{path}: {e}");
                }
            }
            None => eprintln!("mmix-vm: 화면 요청이 없어 {path}을 쓰지 않았다"),
        }
    }
    #[cfg(feature = "stats")]
    if let Some(prefix) = &stats_prefix {
        write_stats(&m, prefix, elapsed, shared.as_deref());
    }
    #[cfg(not(feature = "stats"))]
    let _ = (elapsed, shared, stats_prefix);
    exit(status);
}

/// --stats: <접두어>.txt에 요약, <접두어>.pcs에 게스트 PC 표본("PC 횟수", 많은 순)을 쓴다
#[cfg(feature = "stats")]
fn write_stats(m: &Machine, prefix: &str, elapsed: std::time::Duration, shared: Option<&Shared>) {
    use mmix_vm::machine::map;
    use std::fmt::Write as _;
    let s = &m.stats;
    let b = &m.bus.stats;
    let secs = elapsed.as_secs_f64();
    let mut t = String::new();
    let _ = writeln!(t, "실행 명령 {}  걸린 시간 {:.3} s  초당 명령 {:.0}", s.executed, secs, s.executed as f64 / secs);
    let _ = writeln!(t, "명령 읽기 {}  RAM load {} (명령 읽기 포함)  RAM store {}", b.fetch, b.ram_load, b.ram_store);
    for (i, name) in map::TARGET_NAMES.iter().enumerate() {
        if b.mmio_read[i] + b.mmio_write[i] != 0 {
            let _ = writeln!(t, "MMIO {name:8} 읽기 {:>12}  쓰기 {:>12}", b.mmio_read[i], b.mmio_write[i]);
        }
    }
    let _ = writeln!(t, "host_tick {}  스캔아웃 {} (평균 {:.3} ms)", s.host_ticks, s.scanouts,
                     if s.scanouts > 0 { s.scanout_ns as f64 / s.scanouts as f64 / 1e6 } else { 0.0 });
    if let Some(h) = shared {
        let n = h.presents.load(Ordering::Relaxed);
        let ns = h.present_ns.load(Ordering::Relaxed);
        let _ = writeln!(t, "화면 스레드 옮기기 {n} (평균 {:.3} ms)", if n > 0 { ns as f64 / n as f64 / 1e6 } else { 0.0 });
    }
    let _ = writeln!(t, "\nopcode별 실행 수 (많은 순)");
    let mut ops: Vec<(usize, u64)> = m.cpu.opcodes.iter().copied().enumerate().filter(|&(_, n)| n > 0).collect();
    ops.sort_by(|a, b| b.1.cmp(&a.1));
    for (op, n) in ops {
        let name = disasm(0, (op as u32) << 24);
        let name = name.split_whitespace().next().unwrap_or("?");
        let _ = writeln!(t, "  #{op:02x} {name:8} {n:>14} {:6.2}%", 100.0 * n as f64 / s.executed.max(1) as f64);
    }
    let mut pcs: Vec<(&u64, &u64)> = s.pcs.iter().collect();
    pcs.sort_by(|a, b| b.1.cmp(a.1));
    let p: String = pcs.iter().map(|(pc, n)| format!("{pc:#x} {n}\n")).collect();
    for (path, body) in [(format!("{prefix}.txt"), t), (format!("{prefix}.pcs"), p)] {
        if let Err(e) = std::fs::write(&path, body) {
            eprintln!("{path}: {e}");
        }
    }
}

fn run_headless(mut m: Machine, limit: Option<u64>) -> (Machine, End) {
    let end = m.run(limit);
    (m, end)
}

/// 기계는 별도 스레드에서 돌리고, 주 스레드는 화면·입력을 맡는다
fn run_with_host(mut m: Machine, limit: Option<u64>, scale: usize, kiosk: bool) -> (Machine, End, Option<Arc<Shared>>) {
    let shared = Arc::new(Shared::new());
    m.connect_host(shared.clone());
    // 소리를 낼 수 없으면 소리 없이 돈다. 스트림은 기계가 끝날 때까지 쥐고 있어야 한다
    let _audio = start_audio(&mut m);
    let done = shared.clone();
    let machine = std::thread::spawn(move || {
        let end = m.run(limit);
        done.done.store(true, Ordering::Relaxed);
        (m, end)
    });
    if let Err(e) = frontend(shared.clone(), scale, kiosk) {
        eprintln!("mmix-vm: 화면을 열지 못했다: {e}");
        shared.quit.store(true, Ordering::Relaxed);
    }
    let (m, end) = machine.join().unwrap_or_else(|_| {
        eprintln!("mmix-vm: 기계 스레드가 비정상 종료했다");
        exit(fault::kind(0x5000));
    });
    (m, end, Some(shared))
}

#[cfg(feature = "audio")]
fn start_audio(m: &mut Machine) -> Option<cpal::Stream> {
    let (tx, rx) = std::sync::mpsc::channel();
    match mmix_vm::host::audio::start(rx) {
        Ok(stream) => {
            m.bus.connect_audio(tx);
            Some(stream)
        }
        Err(e) => {
            eprintln!("mmix-vm: 소리를 낼 수 없다: {e}");
            None
        }
    }
}

#[cfg(not(feature = "audio"))]
fn start_audio(_m: &mut Machine) -> Option<()> {
    None
}

/// 화면·입력: --kiosk이거나 키오스크 기능만 있으면 DRM/KMS, 아니면 데스크톱 창
#[allow(unused_variables, unreachable_code)]
fn frontend(shared: Arc<Shared>, scale: usize, kiosk: bool) -> Result<(), String> {
    #[cfg(feature = "kiosk")]
    if kiosk || !cfg!(feature = "desktop") {
        return mmix_vm::host::kiosk::run(shared);
    }
    #[cfg(feature = "desktop")]
    {
        use mmix_vm::host;
        if kiosk {
            return Err("키오스크 기능 없이 빌드했다".to_string());
        }
        let s = host::desktop::scale(scale).ok_or_else(|| format!("--scale {scale}: 1, 2, 4 중 하나"))?;
        return host::desktop::run(shared, s);
    }
    Err("화면 기능 없이 빌드했다(--headless로 실행한다)".to_string())
}
