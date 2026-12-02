//! 타이머(MMIO 블록 34). 0x00 MICROS: 리셋 이후 µs, 읽기 전용. mmix-fpga/pseudo/timer/timer.pseudo
//! 시간은 호스트의 단조 시계로 잰다.

use super::bus::Device;
use crate::cpu::bus::BusError;
use std::time::Instant;

pub struct Timer {
    start: Instant,
}

impl Timer {
    pub fn new() -> Timer {
        Timer { start: Instant::now() }
    }

    pub fn micros(&self) -> u64 {
        self.start.elapsed().as_micros() as u64
    }
}

impl Default for Timer {
    fn default() -> Self {
        Timer::new()
    }
}

impl Device for Timer {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        if off == 0 { Ok(self.micros()) } else { Err(BusError) }
    }

    fn write(&mut self, _off: u64, _data: u64, _mask: u8) -> Result<(), BusError> {
        Err(BusError)
    }
}
