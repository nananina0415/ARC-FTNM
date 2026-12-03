//! 시스템 제어(MMIO 블록 0xFFFD). mmix-fpga/pseudo/boot/boot.pseudo SysControl
//!   0x00 boot   bit0: 1이면 [0, 2^16)이 부트 ROM. 리셋 뒤 1
//!   0x08 FAULT  쓰기: [0..16]을 오류 코드로 폴트에 들어간다
//!   0x10 OFF    쓰기: 꺼짐
//!   0x18 BEEP   쓰기: [8] 동작 중 비프 켜기/끄기, [0..3] n번 울리기
//! FAULT·OFF는 실행 루프가 멈출 이유로 가져간다. BEEP는 버스가 소리 스레드에 넘긴다(소리 연결이 없으면 상태만 둔다).

use super::bus::Device;
use crate::cpu::bus::BusError;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SysEvent {
    Fault(u16),
    Off,
}

pub struct SysControl {
    pub boot: bool,
    /// 동작 중 비프(약 3초마다 한 번)가 켜져 있다
    pub heartbeat: bool,
    /// 지금까지 요청된 비프 횟수
    pub beeps: u64,
    event: Option<SysEvent>,
    /// 아직 소리 스레드에 넘기지 않은 BEEP 쓰기(n번 울리기, 동작 중 비프 상태)
    beep_request: Option<(u8, bool)>,
}

impl SysControl {
    pub fn new() -> SysControl {
        SysControl { boot: true, heartbeat: false, beeps: 0, event: None, beep_request: None }
    }

    #[inline]
    pub fn has_event(&self) -> bool {
        self.event.is_some()
    }

    pub fn take_event(&mut self) -> Option<SysEvent> {
        self.event.take()
    }

    pub fn take_beep(&mut self) -> Option<(u8, bool)> {
        self.beep_request.take()
    }
}

impl Default for SysControl {
    fn default() -> Self {
        SysControl::new()
    }
}

impl Device for SysControl {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        match off {
            0x00 => Ok(self.boot as u64),
            0x08..=0x1f => Ok(0),
            _ => Err(BusError),
        }
    }

    fn write(&mut self, off: u64, data: u64, _mask: u8) -> Result<(), BusError> {
        match off {
            0x00 => self.boot = data & 1 != 0,
            0x08 => self.event = Some(SysEvent::Fault(data as u16)),
            0x10 => self.event = Some(SysEvent::Off),
            0x18 => {
                self.heartbeat = data & 0x100 != 0;
                self.beeps += data & 7;
                self.beep_request = Some(((data & 7) as u8, self.heartbeat));
            }
            _ => return Err(BusError),
        }
        Ok(())
    }
}
