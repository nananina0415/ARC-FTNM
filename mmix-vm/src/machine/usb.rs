//! USB HID 장치(MMIO 블록 35). 읽기 전용 레지스터이고, 입력 연결 전이라 장치 없음(모두 0)으로 읽힌다.
//! mmix-fpga/pseudo/usb/usb.pseudo, drivers/PA100T-EDU/usb.c
//!   0x00 STATUS  0x08 AXES  0x10 BUTTONS  0x18 REPORT  0x20 DEVICE

use super::bus::Device;
use crate::cpu::bus::BusError;

pub struct UsbHid;

fn in_range(off: u64) -> bool {
    off <= 0x20
}

impl Device for UsbHid {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        if in_range(off) { Ok(0) } else { Err(BusError) }
    }

    fn write(&mut self, off: u64, _data: u64, _mask: u8) -> Result<(), BusError> {
        if in_range(off) { Ok(()) } else { Err(BusError) }
    }
}
