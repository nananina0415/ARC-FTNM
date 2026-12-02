//! MicroSD SPI 마스터(MMIO 블록 17)와 SD 카드(SDHC, SPI 모드). 카드 내용은 디스크 이미지 파일이다.
//! 레지스터는 mmix-fpga/pseudo/sd/sd.pseudo, 카드 명령은 drivers/PA100T-EDU/sd_card.c와 nnix-os/rom/sd.s가 쓰는 것을 따른다.
//!   0x00 DATA    쓰기: 한 바이트 주고받기 시작, 읽기: 마지막으로 받은 바이트
//!   0x08 STATUS  bit0: 전송 중(VM은 쓰기와 함께 끝나므로 늘 0)
//!   0x10 CS      bit0: 1이면 카드 선택
//!   0x18 CLKDIV  하위 8비트(값만 기억한다)
//! 이미지가 없으면 카드가 없는 것과 같다(MISO가 늘 1이라 0xFF를 받는다).

use super::bus::Device;
use crate::cpu::bus::BusError;
use std::fs::File;
use std::io::{Read, Seek, SeekFrom, Write};

const SECTOR: u64 = 512;

/// SPI 모드 SD 카드. 명령 6바이트를 받으면 응답을 줄 세워 두고, 호스트가 0xFF를 보낼 때마다 한 바이트씩 낸다
pub struct SdCard {
    image: File,
    out: Vec<u8>,
    outpos: usize,
    cmd: [u8; 6],
    cmdlen: usize,
    idle: bool,
    app: bool,
    /// 쓰기(CMD24): 0 없음, 1 데이터 토큰 대기, 2 데이터 받는 중
    wphase: u8,
    waddr: u64,
    wbuf: Vec<u8>,
}

impl SdCard {
    pub fn new(image: File) -> SdCard {
        SdCard {
            image,
            out: Vec::new(),
            outpos: 0,
            cmd: [0; 6],
            cmdlen: 0,
            idle: true,
            app: false,
            wphase: 0,
            waddr: 0,
            wbuf: Vec::new(),
        }
    }

    fn respond(&mut self, r1: u8) {
        self.out.clear();
        self.outpos = 0;
        self.out.push(0xff); // 명령 뒤 한 바이트 쉬고 R1
        self.out.push(r1);
    }

    fn read_sector(&mut self, lba: u64) -> [u8; 512] {
        let mut buf = [0u8; 512];
        if self.image.seek(SeekFrom::Start(lba * SECTOR)).is_ok() {
            let mut got = 0;
            while got < 512 {
                match self.image.read(&mut buf[got..]) {
                    Ok(0) | Err(_) => break,
                    Ok(n) => got += n,
                }
            }
        }
        buf
    }

    fn command(&mut self) {
        let c = self.cmd[0] & 0x3f;
        let arg = u32::from_be_bytes([self.cmd[1], self.cmd[2], self.cmd[3], self.cmd[4]]) as u64;
        let was_app = std::mem::take(&mut self.app);
        let r1 = self.idle as u8;
        if was_app && c == 41 {
            self.idle = false;
            self.respond(0);
            return;
        }
        match c {
            0 => {
                self.idle = true;
                self.respond(1);
            }
            8 => {
                self.respond(r1);
                self.out.extend_from_slice(&[0, 0, 1, 0xaa]); // R7: 전압 범위, 확인 패턴
            }
            55 => {
                self.app = true;
                self.respond(r1);
            }
            58 => {
                self.respond(r1);
                self.out.extend_from_slice(&[0xc0, 0xff, 0x80, 0]); // OCR: 전원 준비, CCS=1(SDHC)
            }
            16 | 12 => self.respond(r1),
            17 => {
                self.respond(0);
                self.out.push(0xfe); // 데이터 토큰
                let data = self.read_sector(arg);
                self.out.extend_from_slice(&data);
                self.out.extend_from_slice(&[0xff, 0xff]); // CRC
            }
            24 => {
                self.respond(0);
                self.wphase = 1;
                self.waddr = arg;
                self.wbuf.clear();
            }
            _ => self.respond(r1 | 4), // 잘못된 명령
        }
    }

    /// 한 바이트 주고받기(카드가 선택된 상태)
    pub fn exchange(&mut self, tx: u8) -> u8 {
        match self.wphase {
            1 => {
                if tx == 0xfe {
                    self.wphase = 2;
                    return 0xff;
                }
                return self.next_out();
            }
            2 => {
                self.wbuf.push(tx);
                if self.wbuf.len() == 512 + 2 {
                    let ok = self.image.seek(SeekFrom::Start(self.waddr * SECTOR)).is_ok()
                        && self.image.write_all(&self.wbuf[..512]).is_ok();
                    self.wphase = 0;
                    self.out.clear();
                    self.outpos = 0;
                    // 데이터 응답(xxx0_0101 수락, xxx0_1101 쓰기 오류) 뒤 busy
                    self.out.push(if ok { 0xe5 } else { 0xed });
                    self.out.extend_from_slice(&[0, 0, 0, 0]);
                }
                return 0xff;
            }
            _ => {}
        }
        if self.cmdlen == 0 && tx & 0xc0 == 0x40 {
            self.out.clear();
            self.outpos = 0;
            self.cmd[0] = tx;
            self.cmdlen = 1;
            return 0xff;
        }
        if self.cmdlen > 0 {
            self.cmd[self.cmdlen] = tx;
            self.cmdlen += 1;
            if self.cmdlen == 6 {
                self.cmdlen = 0;
                self.command();
            }
            return 0xff;
        }
        self.next_out()
    }

    fn next_out(&mut self) -> u8 {
        match self.out.get(self.outpos) {
            Some(&b) => {
                self.outpos += 1;
                b
            }
            None => 0xff,
        }
    }

    /// CS를 놓으면 받던 명령과 남은 응답을 버린다
    pub fn deselect(&mut self) {
        self.cmdlen = 0;
        self.out.clear();
        self.outpos = 0;
        if self.wphase == 1 {
            self.wphase = 0;
        }
    }
}

pub struct SdSpi {
    pub card: Option<SdCard>,
    selected: bool,
    rx: u8,
    clkdiv: u8,
}

impl SdSpi {
    pub fn new(card: Option<SdCard>) -> SdSpi {
        SdSpi { card, selected: false, rx: 0xff, clkdiv: 0 }
    }
}

impl Device for SdSpi {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        match off {
            0x00 => Ok(self.rx as u64),
            0x08 => Ok(0),
            0x10 => Ok(self.selected as u64),
            0x18 => Ok(self.clkdiv as u64),
            _ => Err(BusError),
        }
    }

    fn write(&mut self, off: u64, data: u64, _mask: u8) -> Result<(), BusError> {
        match off {
            0x00 => {
                self.rx = match (&mut self.card, self.selected) {
                    (Some(card), true) => card.exchange(data as u8),
                    _ => 0xff,
                };
            }
            0x08 => {}
            0x10 => {
                let select = data & 1 != 0;
                if self.selected && !select {
                    if let Some(card) = &mut self.card {
                        card.deselect();
                    }
                }
                self.selected = select;
            }
            0x18 => self.clkdiv = data as u8,
            _ => return Err(BusError),
        }
        Ok(())
    }
}
