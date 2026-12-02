//! 콘솔(MMIO 블록 16): 커널 표준 출력. 옥타 쓰기의 하위 8비트가 한 글자이고 읽으면 0이다.
//! FPGA 디버그 빌드에서는 JTAG 콘솔(mmix-fpga/pseudo/debug/jtag.pseudo)이고, VM은 호스트 표준 출력으로 낸다.

use super::bus::Device;
use crate::cpu::bus::BusError;
use std::io::Write;

pub struct Console {
    line: Vec<u8>,
}

impl Console {
    pub fn new() -> Console {
        Console { line: Vec::new() }
    }

    /// 줄바꿈 전에 모인 글자를 내보낸다
    pub fn flush(&mut self) {
        if !self.line.is_empty() {
            let mut out = std::io::stdout().lock();
            let _ = out.write_all(&self.line);
            let _ = out.flush();
            self.line.clear();
        }
    }
}

impl Default for Console {
    fn default() -> Self {
        Console::new()
    }
}

impl Device for Console {
    fn read(&mut self, _off: u64) -> Result<u64, BusError> {
        Ok(0)
    }

    fn write(&mut self, _off: u64, data: u64, _mask: u8) -> Result<(), BusError> {
        let c = data as u8;
        self.line.push(c);
        if c == b'\n' {
            self.flush();
        }
        Ok(())
    }
}
