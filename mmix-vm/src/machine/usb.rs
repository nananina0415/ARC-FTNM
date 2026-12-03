//! USB HID 장치(MMIO 블록 35). 읽기 전용 레지스터. mmix-fpga/pseudo/usb/usb.pseudo, drivers/PA100T-EDU/usb.c
//!   0x00 STATUS   [1:0] 장치 종류(0 없음, 3 게임패드)
//!   0x08 AXES     [0] 왼쪽 [1] 오른쪽 [8] 위 [9] 아래
//!   0x10 BUTTONS  [0..10] a b c d w x y z p m. p는 누름 상태가 아니라 "뗐다" 표시이고 읽으면 지워진다
//!   0x18 REPORT   마지막 HID 리포트(VM은 0)
//!   0x20 DEVICE   [0..16] VID, [16..32] PID
//! 호스트 연결이나 입력 스크립트가 있으면 조이스틱 0079:0006이 꽂힌 것처럼 그 입력을 낸다(둘 다 있으면 OR).
//! 둘 다 없으면 장치 없음(모두 0)이다.

use super::bus::Device;
use crate::cpu::bus::BusError;
use crate::host::{Shared, input};
use std::sync::Arc;

const VID: u64 = 0x0079;
const PID: u64 = 0x0006;

pub struct UsbHid {
    host: Option<Arc<Shared>>,
    /// P를 짧게 눌렀다 뗐다(PowerControl의 p_release). BUTTONS를 읽으면 지워진다
    pub p_released: bool,
    /// 입력 스크립트가 정한 지금 입력(host::input 비트). Machine::set_input_script
    pub script: Option<u32>,
}

impl UsbHid {
    pub fn new(host: Option<Arc<Shared>>) -> UsbHid {
        UsbHid { host, p_released: false, script: None }
    }

    fn connected(&self) -> bool {
        self.host.is_some() || self.script.is_some()
    }

    fn input(&self) -> u32 {
        self.host.as_ref().map_or(0, |h| h.input()) | self.script.unwrap_or(0)
    }
}

fn in_range(off: u64) -> bool {
    off <= 0x20
}

impl Device for UsbHid {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        if !in_range(off) {
            return Err(BusError);
        }
        if !self.connected() {
            return Ok(0);
        }
        let i = self.input();
        Ok(match off {
            0x00 => 3,
            0x08 => {
                [(input::LEFT, 0), (input::RIGHT, 1), (input::UP, 8), (input::DOWN, 9)]
                    .iter()
                    .fold(0, |v, &(bit, at)| v | (((i & bit) != 0) as u64) << at)
            }
            0x10 => {
                let held = (i & input::BUTTONS & !input::P) as u64;
                (held | (std::mem::take(&mut self.p_released) as u64) << 8) as u64
            }
            0x20 => VID | PID << 16,
            _ => 0,
        })
    }

    fn write(&mut self, off: u64, _data: u64, _mask: u8) -> Result<(), BusError> {
        if in_range(off) { Ok(()) } else { Err(BusError) }
    }
}
