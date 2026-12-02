//! MMIXware 호환 실행기. mmixal이 만든 .mmo를 mmix-sim(mmix.exe)과 같은 규칙으로 적재해 VM의 CPU로 실행한다.
//! mmix.exe와 같은 프로그램을 돌려 표준 출력을 맞춰 보는 데 쓴다.
//!   적재: .mmo의 lopcode, postamble(전역 레지스터·Main), 명령줄 인자(Pool_Segment), `UNSAVE $255`로 시작
//!   TRAP 0,Y,Z 시스템 호출 중 Halt, Fputs, Fwrite(StdOut·StdErr)만 흉내 낸다
//! 사용법: mmo [--trace] [--max 명령수] <파일.mmo> [인자...]

use mmix_vm::cpu::bus::{Bus, BusError, Size};
use mmix_vm::cpu::disasm::disasm;
use mmix_vm::cpu::special::*;
use mmix_vm::cpu::{Config, Cpu, Stop};
use std::collections::HashMap;
use std::io::Write;
use std::process::exit;

/// 쓴 페이지만 잡는 메모리(64비트 주소 전체)
#[derive(Default)]
struct SparseMem {
    pages: HashMap<u64, Box<[u8; 4096]>>,
}

impl SparseMem {
    fn byte(&self, a: u64) -> u8 {
        self.pages.get(&(a >> 12)).map_or(0, |p| p[(a & 0xfff) as usize])
    }

    fn set_byte(&mut self, a: u64, v: u8) {
        self.pages.entry(a >> 12).or_insert_with(|| Box::new([0; 4096]))[(a & 0xfff) as usize] = v;
    }

    fn read(&self, a: u64, n: u64) -> u64 {
        (0..n).fold(0, |v, i| (v << 8) | self.byte(a.wrapping_add(i)) as u64)
    }

    fn write(&mut self, a: u64, n: u64, v: u64) {
        for i in 0..n {
            self.set_byte(a.wrapping_add(i), (v >> (8 * (n - 1 - i))) as u8);
        }
    }

    /// mmo_load: 테트라에 XOR로 싣는다
    fn load_tet(&mut self, a: u64, v: u32) {
        let a = a & !3;
        let old = self.read(a, 4) as u32;
        self.write(a, 4, (old ^ v) as u64);
    }
}

impl Bus for SparseMem {
    fn fetch(&mut self, addr: u64) -> Result<u32, BusError> {
        Ok(self.read(addr, 4) as u32)
    }
    fn load(&mut self, addr: u64, size: Size) -> Result<u64, BusError> {
        Ok(self.read(addr, size.bytes()))
    }
    fn store(&mut self, addr: u64, size: Size, value: u64) -> Result<(), BusError> {
        self.write(addr, size.bytes(), value);
        Ok(())
    }
}

const MM: u8 = 0x98;
const POOL: u64 = 0x4000_0000_0000_0000;
const STACK: u64 = 0x6000_0000_0000_0000;

fn die(msg: &str) -> ! {
    eprintln!("mmo: {msg}");
    exit(2);
}

/// .mmo를 메모리에 싣고 postamble의 G를 돌려준다. mmix-sim.w의 "Load the next item"과 같다
fn load_mmo(data: &[u8], mem: &mut SparseMem) -> u32 {
    let mut pos = 0;
    let mut tet = || -> [u8; 4] {
        if pos + 4 > data.len() {
            die("object file ended early");
        }
        let b = [data[pos], data[pos + 1], data[pos + 2], data[pos + 3]];
        pos += 4;
        b
    };
    let be = |b: [u8; 4]| u32::from_be_bytes(b);
    let b = tet();
    if b[0] != MM || b[1] != 9 || b[2] != 1 {
        die("bad preamble");
    }
    for _ in 1..b[3].max(1) {
        tet();
    }
    let mut cur: u64 = 0;
    let mut pending: Option<[u8; 4]> = None;
    loop {
        let b = pending.take().unwrap_or_else(&mut tet);
        let (y, z) = (b[2] as u64, b[3]);
        let yz = ((b[2] as u32) << 8) | b[3] as u32;
        let mut item = b;
        if b[0] == MM {
            match b[1] {
                0 => item = tet(), // lop_quote: 다음 테트라를 그대로 싣는다
                1 => {
                    let hi = if z == 2 { (y << 56) | ((be(tet()) as u64) << 32) } else { y << 56 };
                    cur = hi | be(tet()) as u64;
                    continue;
                }
                2 => {
                    cur = cur.wrapping_add(yz as u64);
                    continue;
                }
                3 => {
                    let hi = if z == 2 { (y << 56) | ((be(tet()) as u64) << 32) } else { y << 56 };
                    let t = hi | be(tet()) as u64;
                    mem.load_tet(t, (cur >> 32) as u32);
                    mem.load_tet(t + 4, cur as u32);
                    continue;
                }
                4 | 5 => {
                    let (delta, j) = if b[1] == 4 { (yz, 16) } else { (be(tet()), yz) };
                    let back = if delta >= 0x100_0000 { (delta & 0xff_ffff) as i64 - (1i64 << j) } else { delta as i64 };
                    mem.load_tet(cur.wrapping_sub((back << 2) as u64), delta);
                    continue;
                }
                6 => {
                    for _ in 0..z {
                        tet();
                    }
                    continue;
                }
                7 => continue,
                8 => loop {
                    let t = tet();
                    if t[0] == MM {
                        if t[1] != 0 || t[2] != 0 || t[3] != 1 {
                            pending = Some(t);
                            break;
                        }
                        tet();
                    }
                },
                10 => {
                    let g = z as u32;
                    // postamble: Stack_Segment에 UNSAVE할 문맥을 만든다(mmix-sim.w "Load the postamble")
                    let mut aux = STACK + 0x18;
                    mem.write(STACK + 0x10, 8, 2); // rL = 2
                    // 전역 레지스터 $G..$255 (테트라 2(256-G)개)
                    for _ in 2 * g..512 {
                        mem.write(aux, 4, be(tet()) as u64);
                        aux += 4;
                    }
                    mem.write(aux + 8 * 12, 4, (g as u64) << 24); // (rG,rA)
                    return g;
                }
                _ => die("unknown lopcode"),
            }
            if b[1] == 8 {
                continue;
            }
        }
        mem.load_tet(cur, be(item));
        cur = cur.wrapping_add(4) & !3;
    }
}

fn main() {
    let mut args: Vec<String> = std::env::args().skip(1).collect();
    let mut trace = false;
    let mut max = u64::MAX;
    while let Some(a) = args.first() {
        match a.as_str() {
            "--trace" => {
                trace = true;
                args.remove(0);
            }
            "--max" => {
                max = args.get(1).and_then(|v| v.parse().ok()).unwrap_or_else(|| die("--max needs a number"));
                args.drain(0..2);
            }
            _ => break,
        }
    }
    let Some(file) = args.first() else { die("usage: mmo [--trace] [--max N] file.mmo [args...]") };
    let data = std::fs::read(file).unwrap_or_else(|e| die(&format!("{file}: {e}")));
    let mut mem = SparseMem::default();
    let g = load_mmo(&data, &mut mem);

    // 명령줄 인자: M8[Pool+8(k+1)] = argv[k], 문자열은 그 뒤에 옥타 정렬로
    let argc = args.len() as u64;
    let mut x = POOL + 8;
    let mut loc = x + 8 * (argc + 1);
    for a in &args {
        mem.write(x, 8, loc);
        for (i, ch) in a.bytes().enumerate() {
            mem.set_byte(loc + i as u64, ch);
        }
        x += 8;
        loc += 8 + (a.len() as u64 & !7);
    }
    mem.write(POOL, 8, loc);
    mem.write(STACK, 8, argc); // $0 = argc
    mem.write(STACK + 8, 8, POOL + 8); // $1 = argv

    let mut cpu = Cpu::new(Config { halt_on_trap0: false, ..Config::default() });
    let globals_end = STACK + 0x18 + 8 * (256 - g as u64);
    cpu.g[255] = globals_end + 12 * 8;
    cpu.pc = mem.read(globals_end - 8, 8); // Main = 마지막 전역 레지스터($255)
    if mem.read(0xf0, 4) != 0 {
        cpu.pc = 0xf0;
    }
    cpu.insert_instruction(0xfb00_00ff); // UNSAVE 0,$255

    let mut out = std::io::stdout().lock();
    for _ in 0..max {
        let (loc, inst) = match cpu.inserted_instruction() {
            Some(i) => (cpu.pc.wrapping_sub(4), i),
            None => (cpu.pc, mem.read(cpu.pc & !3, 4) as u32),
        };
        if trace {
            eprintln!("{loc:016x}: {inst:08x} {}", disasm(loc, inst));
        }
        // TRAP 0,Y,Z: mmix-sim의 시스템 호출
        if inst >> 24 == 0 && (inst >> 16) & 0xff == 0 && cpu.inserted_instruction().is_none() {
            let (yy, zz) = ((inst >> 8) & 0xff, inst & 0xff);
            cpu.g[RWW] = loc + 4;
            cpu.g[RXX] = (1 << 63) | inst as u64;
            cpu.g[RYY] = cpu.reg(yy as usize);
            cpu.g[RZZ] = cpu.reg(zz as usize);
            let b = cpu.g[255];
            let result = match yy {
                0 if zz == 0 => {
                    let _ = out.flush();
                    exit(0);
                }
                // Fputs: $255가 가리키는 NUL 끝 문자열
                7 if zz == 1 || zz == 2 => {
                    let mut s = Vec::new();
                    while mem.byte(b + s.len() as u64) != 0 {
                        s.push(mem.byte(b + s.len() as u64));
                    }
                    write_to(zz, &s, &mut out);
                    s.len() as u64
                }
                // Fwrite: M8[$255] 버퍼, M8[$255+8] 길이
                6 if zz == 1 || zz == 2 => {
                    let (buf, len) = (mem.read(b, 8), mem.read(b + 8, 8));
                    let s: Vec<u8> = (0..len).map(|i| mem.byte(buf + i)).collect();
                    write_to(zz, &s, &mut out);
                    0
                }
                _ => die(&format!("unsupported system call TRAP 0,{yy},{zz} at #{loc:x}")),
            };
            cpu.g[RBB] = result;
            cpu.g[255] = result;
            cpu.pc = loc + 4;
            continue;
        }
        match cpu.step(&mut mem) {
            Ok(()) => {}
            Err(Stop::Halt) => break,
            Err(Stop::Fault(f)) => {
                let _ = out.flush();
                die(&format!("{f:?}"));
            }
        }
    }
    let _ = out.flush();
}

fn write_to(handle: u32, s: &[u8], out: &mut impl Write) {
    if handle == 1 {
        let _ = out.write_all(s);
    } else {
        let _ = out.flush();
        let _ = std::io::stderr().write_all(s);
    }
}
