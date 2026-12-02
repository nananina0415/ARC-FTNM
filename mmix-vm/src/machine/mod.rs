//! 흉내 내는 보드: CPU, 시스템 버스(RAM과 MMIO 장치). 계획은 mmix-vm/DEVICE_PLAN.md.

pub mod bus;
pub mod map;
pub mod ram;

use crate::board;
use crate::cpu::{Config, Cpu};
use bus::SystemBus;

pub struct Machine {
    pub cpu: Cpu,
    pub bus: SystemBus,
}

impl Machine {
    /// 리셋 상태의 보드. RAM 크기는 보드의 MEM_SIZE
    pub fn new() -> Machine {
        Machine { cpu: Cpu::new(Config::default()), bus: SystemBus::new(board::MEM_SIZE) }
    }
}

impl Default for Machine {
    fn default() -> Self {
        Machine::new()
    }
}
