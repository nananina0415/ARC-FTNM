//! 부트 ROM(MMIO 블록 0~15, 64 KB). 읽기 전용. mmix-fpga/pseudo/boot/boot.pseudo BootRomDevice

use super::bus::Device;
use crate::cpu::bus::BusError;

pub const SIZE: usize = 1 << 16;

pub struct BootRom {
    data: Vec<u8>,
}

impl BootRom {
    /// ROM 이미지(nnix-os/rom이 만든 rom.bin). 64 KB보다 짧으면 나머지는 0
    pub fn new(image: &[u8]) -> Result<BootRom, String> {
        if image.len() > SIZE {
            return Err(format!("ROM 이미지가 {} 바이트로 64 KB를 넘는다", image.len()));
        }
        let mut data = image.to_vec();
        data.resize(SIZE, 0);
        Ok(BootRom { data })
    }
}

impl Device for BootRom {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        let o = (off & !7) as usize;
        Ok(u64::from_be_bytes(self.data[o..o + 8].try_into().unwrap()))
    }

    fn write(&mut self, _off: u64, _data: u64, _mask: u8) -> Result<(), BusError> {
        Err(BusError)
    }
}
