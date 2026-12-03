//! 프레임 변환기(MMIO 블록 0xFF80~0xFFBF). mmix-fpga/pseudo/frame/frame.pseudo와 drivers/fpga/frame.c
//!   0xFF80~0xFF8F 원본 창: 320×200 8비트 화면(줄 간격 320), 모든 크기로 읽고 쓴다
//!   0xFF90 레지스터: 0x00 ctrl/status, 0x08~0x18 출력 버퍼 0~2 주소, 0x20 left, 0x28 right, 0x30 top, 0x38 bottom,
//!                    0x800~0xFFF 팔레트(칸마다 옥타, [16..24] R, [8..16] G, [0..8] B, 쓰기 전용)
//!   0xFFA0~0xFFAF 글자 마스크 창: 줄 y가 y×128부터 80바이트, 바이트 b의 비트 i가 화소 8b+i. 1인 화소는 쓰지 않는다
//! 시작(ctrl bit0)하면 다음 출력 버퍼(마지막 버퍼 + 1)의 프레임을 HDMI에 요청한다.
//! VM은 출력 버퍼에 RGB를 쓰지 않고, 그 순간의 원본·팔레트·창과 CPU가 출력 버퍼에 그린 글자 화소(마스크가 1인 화소)를
//! `Composite`로 넘긴다. 화면 스레드가 표시할 때 합친다(mmix-vm/ARCH_STUDY.md 5번). 게스트가 출력 버퍼의 변환 화소를 읽는 일은 없다고 본다.
//! VM은 변환·화면 반영을 즉시 끝내므로 status는 늘 ready다.

use super::bus::Device;
use super::ram::Ram;
use crate::cpu::bus::BusError;
use std::sync::Arc;

pub const WIDTH: usize = 640;
pub const HEIGHT: usize = 480;
const SOURCE_BYTES: usize = 1 << 16;
const MASK_ROWS: usize = 512;
const MASK_ROW_BYTES: usize = 80;

pub struct FrameConvert {
    source: Box<[u8; SOURCE_BYTES]>,
    palette: [u32; 256],
    mask: Vec<[u8; MASK_ROW_BYTES]>,
    target: [u64; 3],
    left: u64,
    right: u64,
    top: u64,
    bottom: u64,
    /// 마지막으로 요청한 출력 버퍼 번호
    last: usize,
    /// 시작 요청을 받았다(버스가 RAM과 함께 `convert`를 부른다)
    started: bool,
}

/// 변환 시작 때의 원본·팔레트·창과 글자 화소. `compose`가 640×480 화면으로 합친다
pub struct Composite {
    source: Box<[u8; SOURCE_BYTES]>,
    palette: [u32; 256],
    left: u64,
    right: u64,
    top: u64,
    bottom: u64,
    /// (화소 번호 y×640+x, 0x00RRGGBB): CPU가 출력 버퍼에 그린 글자 화소
    text: Vec<(u32, u32)>,
}

impl Composite {
    /// 화면(0x00RRGGBB, 640×480)을 `out`에 쓴다. 변환기와 같은 규칙이다(mmix-fpga/pseudo/frame/frame.pseudo)
    pub fn compose(&self, out: &mut [u32]) {
        let height = self.bottom.wrapping_sub(self.top) & 0x3ff;
        let (mut acc, mut base) = (0u64, 0u64);
        let mut previous = 0u8;
        for (y, row) in out.chunks_exact_mut(WIDTH).enumerate() {
            let y = y as u64;
            let in_row = self.top <= y && y < self.bottom;
            for k in 0..(WIDTH / 2) as u64 {
                let (x0, x1) = (2 * k, 2 * k + 1);
                let in0 = in_row && self.left <= x0 && x0 < self.right;
                let in1 = in_row && self.left <= x1 && x1 < self.right;
                // 원본 위치 s = k - left/2 (9비트), 원본 칸 = base×10 + s/32 (11비트)
                let s = k.wrapping_sub(self.left >> 1) & 0x1ff;
                let cell = (base * 10 + ((s >> 5) & 0xf)) & 0x7ff;
                let byte = self.source[(cell * 32 + (s & 31)) as usize];
                // left가 홀수면 짝수 화소는 앞 쌍의 바이트를 쓴다(줄 첫 쌍의 짝수 화소는 창 밖이다)
                let index0 = if self.left & 1 != 0 { previous } else { byte };
                previous = byte;
                row[x0 as usize] = if in0 { self.palette[index0 as usize] } else { 0 };
                row[x1 as usize] = if in1 { self.palette[byte as usize] } else { 0 };
            }
            // 그림 줄이 끝날 때마다 acc += 200, acc ≥ 높이면 다음 원본 줄
            if in_row {
                acc += 200;
                if acc >= height {
                    acc -= height;
                    base += 1;
                }
            }
        }
        for &(i, c) in &self.text {
            out[i as usize] = c;
        }
    }
}

impl FrameConvert {
    pub fn new() -> FrameConvert {
        FrameConvert {
            source: Box::new([0; SOURCE_BYTES]),
            palette: [0; 256],
            mask: vec![[0; MASK_ROW_BYTES]; MASK_ROWS],
            target: [0; 3],
            left: 0,
            right: 0,
            top: 0,
            bottom: 0,
            last: 0,
            started: false,
        }
    }

    /// 다음 출력 버퍼 번호 = (마지막 + 1) mod 3
    fn next(&self) -> usize {
        (self.last + 1) % 3
    }

    /// 원본 창(64 KB). 렌더 가속기가 그린다
    pub fn screen_mut(&mut self) -> &mut [u8] {
        &mut self.source[..]
    }

    pub fn take_start(&mut self) -> bool {
        std::mem::take(&mut self.started)
    }

    /// 다음 출력 버퍼의 프레임: 그 주소(HDMI에 요청할 프레임)와 합칠 재료. 글자 화소는 출력 버퍼(RAM)에서 읽는다
    pub fn convert(&mut self, ram: &Ram) -> (u64, Arc<Composite>) {
        let current = self.next();
        let out = self.target[current];
        let mut text = Vec::new();
        for (y, row) in self.mask.iter_mut().take(HEIGHT).enumerate() {
            if row.iter().all(|&b| b == 0) {
                continue;
            }
            for x in 0..WIDTH {
                if row[x / 8] >> (x % 8) & 1 != 0 {
                    let i = y * WIDTH + x;
                    let a = out + i as u64 * 3;
                    let c = if ram.contains(a, 3) { ram.read(a, 3) as u32 } else { 0 };
                    text.push((i as u32, c));
                }
            }
            // 변환이 읽은 마스크 줄은 지운다
            *row = [0; MASK_ROW_BYTES];
        }
        self.last = current;
        let picture = Composite {
            source: self.source.clone(),
            palette: self.palette,
            left: self.left,
            right: self.right,
            top: self.top,
            bottom: self.bottom,
            text,
        };
        (out, Arc::new(picture))
    }
}

impl Default for FrameConvert {
    fn default() -> Self {
        FrameConvert::new()
    }
}

/// 옥타 안 바이트 j(0이 낮은 주소)를 쓰는지: 마스크 비트 7-j
fn lane_on(mask: u8, j: usize) -> bool {
    mask >> (7 - j) & 1 != 0
}

impl Device for FrameConvert {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        let o = (off & 0xfff8) as usize;
        match off >> 16 {
            0 => Ok(u64::from_be_bytes(self.source[o..o + 8].try_into().unwrap())),
            1 if off & 0xf000 == 0 => {
                if off & 0x800 != 0 || off & 0x7c0 != 0 {
                    return Ok(0); // 팔레트(쓰기 전용)와 레지스터 범위 밖
                }
                Ok(match (off >> 3) & 7 {
                    0 => 1 | ((self.next() as u64) << 8), // ready, 다음 출력 버퍼
                    i @ 1..=3 => self.target[i as usize - 1],
                    4 => self.left,
                    5 => self.right,
                    6 => self.top,
                    _ => self.bottom,
                })
            }
            2 => {
                let (row, octa) = (((off >> 7) & 0x1ff) as usize, ((off >> 3) & 0xf) as usize);
                if octa >= 10 {
                    return Ok(0);
                }
                Ok(u64::from_be_bytes(self.mask[row][octa * 8..octa * 8 + 8].try_into().unwrap()))
            }
            _ => Err(BusError),
        }
    }

    fn write(&mut self, off: u64, data: u64, mask: u8) -> Result<(), BusError> {
        let bytes = data.to_be_bytes();
        match off >> 16 {
            0 => {
                let o = (off & 0xfff8) as usize;
                for j in 0..8 {
                    if lane_on(mask, j) {
                        self.source[o + j] = bytes[j];
                    }
                }
            }
            1 if off & 0xf000 == 0 => {
                if off & 0x800 != 0 {
                    self.palette[((off >> 3) & 0xff) as usize] = data as u32 & 0xff_ffff;
                } else if off & 0x7c0 == 0 {
                    match (off >> 3) & 7 {
                        0 => self.started |= data & 1 != 0,
                        i @ 1..=3 => self.target[i as usize - 1] = data & 0x3fff_ffe0,
                        4 => self.left = data & 0x3ff,
                        5 => self.right = data & 0x3ff,
                        6 => self.top = data & 0x1ff,
                        _ => self.bottom = data & 0x1ff,
                    }
                }
            }
            2 => {
                let (row, octa) = (((off >> 7) & 0x1ff) as usize, ((off >> 3) & 0xf) as usize);
                if octa < 10 {
                    for j in 0..8 {
                        if lane_on(mask, j) {
                            self.mask[row][octa * 8 + j] = bytes[j];
                        }
                    }
                }
            }
            _ => return Err(BusError),
        }
        Ok(())
    }
}
