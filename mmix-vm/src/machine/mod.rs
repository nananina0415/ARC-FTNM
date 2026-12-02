//! 흉내 내는 보드: CPU, 시스템 버스(RAM과 MMIO 장치). 계획은 mmix-vm/DEVICE_PLAN.md.

pub mod audio;
pub mod bus;
pub mod console;
pub mod fault;
pub mod frame;
pub mod hdmi;
pub mod map;
pub mod ram;
pub mod rom;
pub mod sd;
pub mod sys;
pub mod timer;
pub mod usb;

use crate::board;
use crate::cpu::{Config, Cpu, Fault, Stop};
use bus::SystemBus;
use rom::BootRom;
use sd::{SdCard, SdSpi};
use std::fs::File;
use sys::SysEvent;

/// 실행이 끝난 이유
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum End {
    /// TRAP 0,0,0
    Halt,
    /// CPU가 멈췄다(명령·메모리 오류)
    CpuFault(Fault),
    /// 시스템 제어 FAULT에 쓴 오류 코드
    Fault(u16),
    /// 시스템 제어 OFF
    Off,
    /// 정한 명령 수를 다 실행했다
    Limit,
}

pub struct Machine {
    pub cpu: Cpu,
    pub bus: SystemBus,
}

impl Machine {
    /// 리셋 상태의 보드. RAM 크기는 보드의 MEM_SIZE. `sd`는 SD 카드 디스크 이미지(없으면 카드 없음)
    pub fn new(rom: BootRom, sd: Option<File>) -> Machine {
        let sd = SdSpi::new(sd.map(SdCard::new));
        Machine { cpu: Cpu::new(Config::default()), bus: SystemBus::new(board::MEM_SIZE, rom, sd) }
    }

    /// 명령을 `limit`개(없으면 끝날 때까지) 실행한다. 끝나면 콘솔에 남은 글자를 내보낸다
    pub fn run(&mut self, limit: Option<u64>) -> End {
        let end = self.run_inner(limit);
        self.bus.console.flush();
        end
    }

    fn run_inner(&mut self, limit: Option<u64>) -> End {
        let mut n = 0u64;
        loop {
            if limit.is_some_and(|l| n >= l) {
                return End::Limit;
            }
            n += 1;
            match self.cpu.step(&mut self.bus) {
                Ok(()) => {}
                Err(Stop::Halt) => return End::Halt,
                Err(Stop::Fault(f)) => return End::CpuFault(f),
            }
            if let Some(e) = self.bus.sys.take_event() {
                return match e {
                    SysEvent::Fault(code) => End::Fault(code),
                    SysEvent::Off => End::Off,
                };
            }
        }
    }
}
