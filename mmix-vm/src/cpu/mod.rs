//! MMIX CPU 해석기. 명령 의미와 레지스터 스택은 MMIXware `mmix-sim.w`를 따른다(mmix-vm/CPU_PLAN.md).

pub mod bus;
pub mod opcode;
pub mod special;

use bus::{Bus, Size};
use opcode::*;
use special::*;

/// CPU 설정
#[derive(Clone, Debug)]
pub struct Config {
    /// 로컬 레지스터 링 크기(2의 거듭제곱, 256 이상)
    pub ring_size: usize,
    /// `#00000000`(TRAP 0,0,0)을 정지로 처리한다(FPGA 런타임 관례)
    pub halt_on_trap0: bool,
}

impl Default for Config {
    fn default() -> Self {
        Config { ring_size: 256, halt_on_trap0: true }
    }
}

/// 실행을 멈춘 이유
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Stop {
    /// TRAP 0,0,0 (`halt_on_trap0`)
    Halt,
    Fault(Fault),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Fault {
    /// 명령을 읽지 못했다
    Fetch { loc: u64 },
    /// 데이터 읽기·쓰기 실패(레지스터 스택 spill·fill 포함)
    Memory { loc: u64, addr: u64 },
    /// 형식이 잘못된 명령
    Illegal { loc: u64, inst: u32 },
}

/// 결과를 쓸 레지스터
#[derive(Clone, Copy, Debug)]
enum Dest {
    Global(usize),
    /// 로컬 링의 칸 번호
    Local(usize),
}

/// 실행 중인 명령 하나의 피연산자와 결과. 이름은 mmix-sim.w의 변수와 같다.
struct Ctx {
    loc: u64,
    inst: u32,
    op: u8,
    xx: usize,
    yy: usize,
    zz: usize,
    yz: u64,
    /// 결과
    x: u64,
    y: u64,
    z: u64,
    /// 보조 결과
    a: u64,
    /// $X 또는 셋째 피연산자
    b: u64,
    /// y + z (메모리 주소)
    w: u64,
    /// 이 명령이 낸 산술 예외(special::exc)
    exc: u32,
    dest: Option<Dest>,
}

pub struct Cpu {
    /// 특수 레지스터(0..32)와 전역 레지스터(G..256)
    pub g: [u64; 256],
    /// 로컬 레지스터 링
    l: Vec<u64>,
    lmask: u32,
    /// rL, rG
    big_l: u32,
    big_g: u32,
    /// rO/8, rS/8 (링 크기로 나머지를 취해 쓴다)
    o: u32,
    s: u32,
    /// 다음 명령 주소
    pub pc: u64,
    pub config: Config,
}

impl Cpu {
    pub fn new(config: Config) -> Cpu {
        assert!(config.ring_size >= 256 && config.ring_size.is_power_of_two(), "링 크기는 256 이상의 2의 거듭제곱");
        let mut cpu = Cpu {
            g: [0; 256],
            l: vec![0; config.ring_size],
            lmask: (config.ring_size - 1) as u32,
            big_l: 0,
            big_g: 255,
            o: 0,
            s: 0,
            pc: 0,
            config,
        };
        cpu.reset();
        cpu
    }

    /// FPGA 리셋과 같다: 모든 레지스터 0, L=0, G=255, rO=rS=0, PC=0
    pub fn reset(&mut self) {
        self.g = [0; 256];
        self.l.fill(0);
        self.big_l = 0;
        self.big_g = 255;
        self.o = 0;
        self.s = 0;
        self.g[RG] = 255;
        self.pc = 0;
    }

    /// 레지스터 $r의 현재 값(마진 레지스터는 0)
    pub fn reg(&self, r: usize) -> u64 {
        if r as u32 >= self.big_g {
            self.g[r]
        } else if (r as u32) < self.big_l {
            self.l[self.ring(r as u32)]
        } else {
            0
        }
    }

    fn ring(&self, k: u32) -> usize {
        (self.o.wrapping_add(k) & self.lmask) as usize
    }

    fn write(&mut self, dest: Dest, value: u64) {
        match dest {
            Dest::Global(r) => self.g[r] = value,
            Dest::Local(k) => self.l[k] = value,
        }
    }

    /// 로컬 레지스터 하나를 늘린다. 링이 차면 가장 오래된 칸을 메모리로 내보낸다.
    fn increase_l<B: Bus>(&mut self, bus: &mut B, loc: u64) -> Result<(), Stop> {
        let k = self.ring(self.big_l);
        self.l[k] = 0;
        self.big_l += 1;
        self.g[RL] = self.big_l as u64;
        if self.s.wrapping_sub(self.o).wrapping_sub(self.big_l) & self.lmask == 0 {
            self.stack_store(bus, loc)?;
        }
        Ok(())
    }

    /// 링의 가장 오래된 칸(S)을 M8[rS]에 쓰고 rS를 8 늘린다
    fn stack_store<B: Bus>(&mut self, bus: &mut B, loc: u64) -> Result<(), Stop> {
        let addr = self.g[RS];
        let k = (self.s & self.lmask) as usize;
        bus.store(Size::Octa.align(addr), Size::Octa, self.l[k]).map_err(|_| mem_fault(loc, addr))?;
        self.g[RS] = addr.wrapping_add(8);
        self.s = self.s.wrapping_add(1);
        Ok(())
    }

    /// `stack_store`의 반대: rS를 8 줄이고 M8[rS]를 링 칸 S에 읽는다
    fn stack_load<B: Bus>(&mut self, bus: &mut B, loc: u64) -> Result<(), Stop> {
        self.s = self.s.wrapping_sub(1);
        let addr = self.g[RS].wrapping_sub(8);
        self.g[RS] = addr;
        let k = (self.s & self.lmask) as usize;
        self.l[k] = bus.load(Size::Octa.align(addr), Size::Octa).map_err(|_| mem_fault(loc, addr))?;
        Ok(())
    }

    /// 명령 하나를 실행한다
    pub fn step<B: Bus>(&mut self, bus: &mut B) -> Result<(), Stop> {
        let loc = self.pc;
        let inst = bus.fetch(loc & !3).map_err(|_| Stop::Fault(Fault::Fetch { loc }))?;
        self.pc = loc.wrapping_add(4);
        let op = (inst >> 24) as u8;
        let mut c = Ctx {
            loc,
            inst,
            op,
            xx: ((inst >> 16) & 0xff) as usize,
            yy: ((inst >> 8) & 0xff) as usize,
            zz: (inst & 0xff) as usize,
            yz: (inst & 0xffff) as u64,
            x: 0,
            y: 0,
            z: 0,
            a: 0,
            b: 0,
            w: 0,
            exc: 0,
            dest: None,
        };
        let info = &INFO[op as usize];
        let f = info.flags;
        if f & REL_ADDR != 0 {
            // 상대 주소: 앞쪽은 YZ(JMP는 XYZ)를 그대로, 뒤쪽(홀수 opcode)은 2^16(2^24)을 뺀다
            let mut yz = if op & 0xfe == JMP { (inst & 0xff_ffff) as i64 } else { (inst & 0xffff) as i64 };
            if op & 1 != 0 {
                yz -= if op == JMPB { 0x100_0000 } else { 0x1_0000 };
            }
            c.y = self.pc;
            c.z = loc.wrapping_add((yz << 2) as u64);
        }
        self.install_operands(&mut c, info);
        if f & X_DEST != 0 {
            c.dest = Some(self.install_dest(c.xx, bus, loc)?);
        }
        c.w = c.y.wrapping_add(c.z);
        self.execute(&mut c, bus)
    }

    fn install_operands(&mut self, c: &mut Ctx, info: &OpInfo) {
        let f = info.flags;
        if f & X_SOURCE != 0 {
            c.b = self.reg(c.xx);
        }
        if info.third != NO_THIRD {
            c.b = self.g[info.third as usize];
        }
        if f & Z_IMMED != 0 {
            c.z = c.zz as u64;
        } else if f & Z_SOURCE != 0 {
            c.z = self.reg(c.zz);
        } else if c.op & 0xf0 == SETH {
            // SET·INC·OR·ANDN 와이드 즉치: z는 YZ를 자리에 맞춰 민 값, y는 $X
            c.z = c.yz << (48 - 16 * (c.op & 3) as u32);
            c.y = c.b;
        }
        if f & Y_IMMED != 0 {
            c.y = c.yy as u64;
        } else if f & Y_SOURCE != 0 {
            c.y = self.reg(c.yy);
        }
    }

    /// $X를 결과 레지스터로 정한다. X가 rL 이상인 로컬이면 rL을 늘린다.
    fn install_dest<B: Bus>(&mut self, xx: usize, bus: &mut B, loc: u64) -> Result<Dest, Stop> {
        if xx as u32 >= self.big_g {
            return Ok(Dest::Global(xx));
        }
        while xx as u32 >= self.big_l {
            self.increase_l(bus, loc)?;
        }
        Ok(Dest::Local(self.ring(xx as u32)))
    }

    fn store_x(&mut self, c: &Ctx) {
        if let Some(d) = c.dest {
            self.write(d, c.x);
        }
    }

    fn execute<B: Bus>(&mut self, c: &mut Ctx, bus: &mut B) -> Result<(), Stop> {
        let _ = bus;
        match c.op {
            _ => return Err(illegal(c)),
        }
    }
}

fn mem_fault(loc: u64, addr: u64) -> Stop {
    Stop::Fault(Fault::Memory { loc, addr })
}

fn illegal(c: &Ctx) -> Stop {
    Stop::Fault(Fault::Illegal { loc: c.loc, inst: c.inst })
}
