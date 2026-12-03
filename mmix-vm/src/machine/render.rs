//! 렌더 가속기(MMIO 블록 0xFFFC). mmix-fpga/pseudo/render/render.pseudo와 nnix-os/kernel/device/render.h
//!   0x000 status(읽기), 0x008 id(읽기), 0x010 colormap 칸 번호, 0x018 colormap 데이터(쓰면 칸 번호 + 1)
//!   0x100 기둥 A, 0x108 기둥 넣기, 0x200 span A, 0x208 span B, 0x210 span 넣기, 0x300 어둡게 하기 넣기
//! 블록 안 주소 [8..12]가 영역, [3..5]가 영역 안 레지스터이고 [5..8]이 0이 아니면 오류다.
//! VM은 넣은 명령을 버스가 곧바로 프레임 변환기 원본 창에 그리므로 status는 늘 0이다.
//! 그리는 결과는 FPGA 코어와 같다: frac·step은 하위 23비트(span은 22비트), 목적지는 16비트, colormap 칸 번호는 11비트에서 돈다.

use super::bus::Device;
use super::ram::Ram;
use crate::cpu::bus::BusError;

const ID: u64 = 0x5245_4E44;
const SHADE_OCTAS: usize = 2048;
/// 원본 창의 32바이트 칸 수(320×200 / 32)
const SCREEN_CELLS: u64 = 2000;

/// 넣은 명령. 버스가 `draw`로 그린다
#[derive(Clone, Copy, Debug)]
enum Command {
    Column { a: u64, b: u64 },
    Span { a: u64, b: u64, c: u64 },
    Darken { d: u64 },
}

pub struct RenderAccel {
    shades: Box<[u64; SHADE_OCTAS]>,
    shade_index: usize,
    column_a: u64,
    span_a: u64,
    span_b: u64,
    pending: Option<Command>,
}

impl RenderAccel {
    pub fn new() -> RenderAccel {
        RenderAccel { shades: Box::new([0; SHADE_OCTAS]), shade_index: 0, column_a: 0, span_a: 0, span_b: 0, pending: None }
    }

    /// colormap `map`의 `texel` 번째 바이트(칸 = 번호 × 32 + texel / 8, MMIX 바이트 순서)
    fn shade(&self, map: u64, texel: u8) -> u8 {
        let cell = ((map << 5) | (texel as u64 >> 3)) as usize & (SHADE_OCTAS - 1);
        (self.shades[cell] >> (56 - 8 * (texel & 7) as u32)) as u8
    }

    /// 넣은 명령이 있으면 RAM의 텍스처·flat으로 원본 창(`screen`, 64 KB)에 그린다
    pub fn draw(&mut self, ram: &Ram, screen: &mut [u8]) {
        let Some(command) = self.pending.take() else { return };
        match command {
            Command::Column { a, b } => {
                let source = a & 0x3fff_ffff;
                let mut dest = (a >> 32) & 0xffff;
                let count = (a >> 48) & 0xff;
                let map = (a >> 56) & 0x3f;
                let (mut frac, step) = (b & 0x7f_ffff, (b >> 32) & 0x7f_ffff);
                for _ in 0..count {
                    let texel = ram.byte_or_zero(source + ((frac >> 16) & 127));
                    screen[dest as usize] = self.shade(map, texel);
                    dest = (dest + 320) & 0xffff;
                    frac = (frac + step) & 0x7f_ffff;
                }
            }
            Command::Span { a, b, c } => {
                let flat = a & 0x3fff_ffff;
                let mut dest = (a >> 32) & 0xffff;
                let count = (a >> 48) & 0x1ff;
                let map = (a >> 58) & 0x3f;
                let (mut xfrac, mut yfrac) = (b & 0x3f_ffff, (b >> 32) & 0x3f_ffff);
                let (xstep, ystep) = (c & 0x3f_ffff, (c >> 32) & 0x3f_ffff);
                for _ in 0..count {
                    let spot = (((yfrac >> 16) & 63) << 6) | ((xfrac >> 16) & 63);
                    let texel = ram.byte_or_zero(flat + spot);
                    screen[dest as usize] = self.shade(map, texel);
                    dest = (dest + 1) & 0xffff;
                    xfrac = (xfrac + xstep) & 0x3f_ffff;
                    yfrac = (yfrac + ystep) & 0x3f_ffff;
                }
            }
            Command::Darken { d } => {
                // 시작 칸부터 마지막 칸(1999)까지. 칸 번호는 11비트에서 돈다
                let mut cell = d & 0x7ff;
                let map = (d >> 11) & 0x3f;
                loop {
                    for i in 0..32 {
                        let at = (cell * 32 + i) as usize;
                        screen[at] = self.shade(map, screen[at]);
                    }
                    if cell == SCREEN_CELLS - 1 {
                        break;
                    }
                    cell = (cell + 1) & 0x7ff;
                }
            }
        }
    }
}

impl Default for RenderAccel {
    fn default() -> Self {
        RenderAccel::new()
    }
}

/// 블록 안 주소의 (영역, 영역 안 레지스터). [5..8]이 0이 아니거나 영역이 4 이상이면 없는 주소
fn register(off: u64) -> Option<(u64, u64)> {
    let (region, slot) = ((off >> 8) & 0xf, (off >> 3) & 3);
    if (off >> 5) & 7 != 0 || off >> 12 != 0 {
        return None;
    }
    match (region, slot) {
        (0, _) | (1, 0..=1) | (2, 0..=2) | (3, 0) => Some((region, slot)),
        _ => None,
    }
}

impl Device for RenderAccel {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        let (region, slot) = register(off).ok_or(BusError)?;
        Ok(match (region, slot) {
            (0, 1) => ID,
            _ => 0, // status(늘 0)와 쓰기 레지스터
        })
    }

    fn write(&mut self, off: u64, data: u64, _mask: u8) -> Result<(), BusError> {
        let (region, slot) = register(off).ok_or(BusError)?;
        match (region, slot) {
            (0, 2) => self.shade_index = (data & 0x7ff) as usize,
            (0, 3) => {
                self.shades[self.shade_index] = data;
                self.shade_index = (self.shade_index + 1) & (SHADE_OCTAS - 1);
            }
            (1, 0) => self.column_a = data,
            (1, 1) => self.pending = Some(Command::Column { a: self.column_a, b: data }),
            (2, 0) => self.span_a = data,
            (2, 1) => self.span_b = data,
            (2, 2) => self.pending = Some(Command::Span { a: self.span_a, b: self.span_b, c: data }),
            (3, 0) => self.pending = Some(Command::Darken { d: (data & 0x7ff) | ((data >> 16 & 0x3f) << 11) }),
            _ => {} // status, id
        }
        Ok(())
    }
}
