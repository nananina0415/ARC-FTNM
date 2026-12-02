//! HDMI 출력 레지스터(MMIO 블록 24~27). mmix-fpga/pseudo/hdmi/hdmi.pseudo와 drivers/PA100T-EDU/video.c
//!   0x00 width  0x08 height  0x10 dma_addr  0x18 dma_stride  (하위 16/16/30/24비트)
//!   0x20 ctrl   쓰기 bit0=1: dma_addr의 프레임으로 바꾸기 요청. 읽기 bit0: 아직 반영 전
//!   0x28 status bit0: 마지막 요청의 프레임이 반영됐다
//! 화면은 640×480 고정이고 프레임은 RAM의 RGB 24비트다. VM은 요청을 즉시 반영하고, 지금 화면을 `snapshot`으로 꺼낸다.

use super::bus::Device;
use super::ram::Ram;
use crate::cpu::bus::BusError;

pub const WIDTH: usize = 640;
pub const HEIGHT: usize = 480;

pub struct Hdmi {
    width: u64,
    height: u64,
    address: u64,
    stride: u64,
    status: bool,
    /// 화면에 나가는 프레임 주소. 첫 요청 전에는 없다(FPGA는 시험 패턴)
    shown: Option<u64>,
}

impl Hdmi {
    pub fn new() -> Hdmi {
        Hdmi { width: 0, height: 0, address: 0, stride: 0, status: false, shown: None }
    }

    /// 프레임 변환기의 요청: 주소를 바꾸고 그 프레임으로 바꾼다
    pub fn present(&mut self, address: u64) {
        self.address = address & 0x3fff_ffff;
        self.request();
    }

    fn request(&mut self) {
        self.shown = Some(self.address);
        self.status = true;
    }

    /// 지금 화면(640×480 RGB 바이트, 줄마다 stride 간격으로 읽는다). 첫 요청 전이면 `None`
    pub fn snapshot(&self, ram: &Ram) -> Option<Vec<u8>> {
        let base = self.shown?;
        let stride = if self.stride == 0 { (WIDTH * 3) as u64 } else { self.stride };
        let mut rgb = vec![0u8; WIDTH * HEIGHT * 3];
        for (y, row) in rgb.chunks_exact_mut(WIDTH * 3).enumerate() {
            ram.copy_out(base + y as u64 * stride, row);
        }
        Some(rgb)
    }

    /// 화면에 나가는 픽셀(0x00RRGGBB). 첫 요청 전에는 FPGA와 같은 시험 패턴
    pub fn scanout(&self, ram: &Ram, out: &mut [u32]) {
        match self.snapshot(ram) {
            Some(rgb) => {
                for (p, c) in out.iter_mut().zip(rgb.chunks_exact(3)) {
                    *p = (c[0] as u32) << 16 | (c[1] as u32) << 8 | c[2] as u32;
                }
            }
            None => test_pattern(out),
        }
    }
}

/// 시험 패턴(mmix-fpga/pseudo/hdmi/hdmi.pseudo): 32화소 바둑판(밝은 칸 0x80, 어두운 칸 0x40),
/// 가장자리 1화소 선(위 빨강, 아래 초록, 왼쪽 파랑, 오른쪽 노랑), 가운데 십자선(x=320, y=240 흰색)
pub fn test_pattern(out: &mut [u32]) {
    for y in 0..HEIGHT {
        for x in 0..WIDTH {
            let (top, bottom, left, right) = (y == 0, y == HEIGHT - 1, x == 0, x == WIDTH - 1);
            let center = x == 320 || y == 240;
            let line = top || bottom || left || right || center;
            let c = if line {
                let r = (top || right || center) as u32 * 0xff;
                let g = (bottom || right || center) as u32 * 0xff;
                let b = (left || center) as u32 * 0xff;
                r << 16 | g << 8 | b
            } else if (x >> 5 ^ y >> 5) & 1 != 0 {
                0x80_8080
            } else {
                0x40_4040
            };
            out[y * WIDTH + x] = c;
        }
    }
}

impl Default for Hdmi {
    fn default() -> Self {
        Hdmi::new()
    }
}

/// 블록 24 기준 0x00~0x2F만 레지스터다
fn in_range(off: u64) -> bool {
    off & 0x3fc0 == 0 && off & 0x30 != 0x30
}

impl Device for Hdmi {
    fn read(&mut self, off: u64) -> Result<u64, BusError> {
        if !in_range(off) {
            return Err(BusError);
        }
        Ok(match (off >> 3) & 7 {
            0 => self.width,
            1 => self.height,
            2 => self.address,
            3 => self.stride,
            4 => 0, // 반영 대기 없음
            _ => self.status as u64,
        })
    }

    fn write(&mut self, off: u64, data: u64, _mask: u8) -> Result<(), BusError> {
        if !in_range(off) {
            return Err(BusError);
        }
        match (off >> 3) & 7 {
            0 => self.width = data & 0xffff,
            1 => self.height = data & 0xffff,
            2 => self.address = data & 0x3fff_ffff,
            3 => self.stride = data & 0xff_ffff,
            4 if data & 1 != 0 => self.request(),
            _ => {}
        }
        Ok(())
    }
}
