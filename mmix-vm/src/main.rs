//! mmix-vm: 흉내 내는 보드에서 BIOS ROM부터 실행한다.
//! 사용법: mmix-vm --rom <rom.bin> [--sd <디스크 이미지>] [--max 명령수] [--ppm <파일>]
//!   --ppm: 끝날 때 화면(640×480)을 PPM 파일로 저장한다

use mmix_vm::board;
use mmix_vm::machine::hdmi;
use mmix_vm::machine::rom::BootRom;
use mmix_vm::machine::{End, Machine};
use std::process::exit;

fn usage() -> ! {
    eprintln!("사용법: mmix-vm --rom <rom.bin> [--sd <디스크 이미지>] [--max 명령수] [--ppm <파일>]");
    exit(2);
}

fn main() {
    let mut rom_path = None;
    let mut sd_path = None;
    let mut ppm_path = None;
    let mut limit = None;
    let mut args = std::env::args().skip(1);
    while let Some(a) = args.next() {
        match a.as_str() {
            "--rom" => rom_path = Some(args.next().unwrap_or_else(|| usage())),
            "--sd" => sd_path = Some(args.next().unwrap_or_else(|| usage())),
            "--ppm" => ppm_path = Some(args.next().unwrap_or_else(|| usage())),
            "--max" => limit = Some(args.next().and_then(|v| v.parse().ok()).unwrap_or_else(|| usage())),
            _ => usage(),
        }
    }
    let rom_path = rom_path.unwrap_or_else(|| usage());
    let image = std::fs::read(&rom_path).unwrap_or_else(|e| {
        eprintln!("{rom_path}: {e}");
        exit(2);
    });
    let rom = BootRom::new(&image).unwrap_or_else(|e| {
        eprintln!("{rom_path}: {e}");
        exit(2);
    });
    eprintln!("mmix-vm: 보드 {}, RAM {:#x} bytes", board::NAME, board::MEM_SIZE);

    let sd = sd_path.map(|p| {
        std::fs::OpenOptions::new().read(true).write(true).open(&p).unwrap_or_else(|e| {
            eprintln!("{p}: {e}");
            exit(2);
        })
    });

    let mut m = Machine::new(rom, sd);
    let end = m.run(limit);
    let pc = m.cpu.pc;
    match end {
        End::Halt => eprintln!("mmix-vm: HALT (pc #{pc:x})"),
        End::CpuFault(f) => eprintln!("mmix-vm: CPU 폴트 {f:?}"),
        End::Fault(code) => eprintln!("mmix-vm: 폴트 코드 #{code:04x} (pc #{pc:x})"),
        End::Off => eprintln!("mmix-vm: 꺼짐"),
        End::Limit => eprintln!("mmix-vm: 명령 수 한도 (pc #{pc:x})"),
    }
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
    exit(match end {
        End::Halt | End::Off | End::Limit => 0,
        _ => 1,
    });
}
