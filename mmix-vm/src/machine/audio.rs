//! OPL3(MMIO 블록 0xFFFF)와 오디오 믹서(0xFFFE)의 레지스터. 소리는 내지 않고 상태만 둔다.
//! mmix-fpga/pseudo/audio/opl.pseudo, mixer.pseudo, drivers/fpga/audio.c
//!   OPL   0x00 addr(9비트, bit8 = 보조 뱅크)  0x08 data(8비트)  0x10 status bit0 busy(VM은 늘 0)
//!   믹서  0x00 sfx_buf_ptr(30비트)  0x08 sfx_buf_len(24비트)  0x10 sfx_sample_rate(16비트)
//!         0x18 ctrl 쓰기 bit0=1: 버퍼 재생 시작, 읽기 bit0: 시작 전(VM은 늘 0)

use super::bus::Device;
use crate::cpu::bus::BusError;

pub struct Opl {
    address: u16,
    /// OPL3 레지스터 512개(보조 뱅크 포함)에 마지막으로 쓴 값
    pub regs: [u8; 512],
}

impl Opl {
    pub fn new() -> Opl {
        Opl { address: 0, regs: [0; 512] }
    }
}

impl Default for Opl {
    fn default() -> Self {
        Opl::new()
    }
}

impl Device for Opl {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        match off {
            0x00 | 0x08 | 0x10 => Ok(0),
            _ => Err(BusError),
        }
    }

    fn write(&mut self, off: u64, data: u64, _mask: u8) -> Result<(), BusError> {
        match off {
            0x00 => self.address = data as u16 & 0x1ff,
            0x08 => self.regs[self.address as usize] = data as u8,
            0x10 => {}
            _ => return Err(BusError),
        }
        Ok(())
    }
}

/// 재생을 요청한 효과음 버퍼
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct SfxBuffer {
    pub address: u64,
    pub length: u64,
    pub rate: u64,
}

pub struct Mixer {
    pointer: u64,
    length: u64,
    rate: u64,
    /// 지금까지 재생을 요청한 버퍼 수와 마지막 요청
    pub requests: u64,
    pub last: Option<SfxBuffer>,
}

impl Mixer {
    pub fn new() -> Mixer {
        Mixer { pointer: 0, length: 0, rate: 0, requests: 0, last: None }
    }
}

impl Default for Mixer {
    fn default() -> Self {
        Mixer::new()
    }
}

impl Device for Mixer {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        match off {
            0x00 => Ok(self.pointer),
            0x08 => Ok(self.length),
            0x10 => Ok(self.rate),
            0x18 => Ok(0),
            _ => Err(BusError),
        }
    }

    fn write(&mut self, off: u64, data: u64, _mask: u8) -> Result<(), BusError> {
        match off {
            0x00 => self.pointer = data & 0x3fff_ffff,
            0x08 => self.length = data & 0xff_ffff,
            0x10 => self.rate = data & 0xffff,
            0x18 => {
                if data & 1 != 0 {
                    self.requests += 1;
                    self.last = Some(SfxBuffer { address: self.pointer, length: self.length, rate: self.rate });
                }
            }
            _ => return Err(BusError),
        }
        Ok(())
    }
}
