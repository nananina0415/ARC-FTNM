//! 시스템 버스: CPU의 주소를 RAM과 MMIO 장치로 나눈다.
//!   [2^48, 2^49)는 MMIO, boot=1이면 [0, 2^16)도 MMIO(부트 ROM), 그 밖은 RAM [0, MEM_SIZE)이고 나머지는 오류다.
//!   MMIO 읽기는 옥타를 읽어 필요한 바이트를 고르고, 쓰기는 옥타와 바이트 마스크로 장치에 넘긴다.

use super::audio::{Mixer, Opl};
use super::console::Console;
use super::frame::FrameConvert;
use super::hdmi::Hdmi;
use super::map::{self, Target};
use super::ram::Ram;
use super::render::RenderAccel;
use super::rom::BootRom;
use super::sd::SdSpi;
use super::sys::SysControl;
use super::timer::Timer;
use super::usb::UsbHid;
use crate::cpu::bus::{Bus, BusError, RamView, Size};
use crate::host::AudioEvent;
use std::sync::mpsc::Sender;

const MMIO_BASE: u64 = 1 << 48;
const BOOT_WINDOW: u64 = 1 << 16;

/// MMIO 장치. 오프셋은 장치 첫 블록 기준, 값은 MMIX 옥타(낮은 주소의 바이트가 상위)다
pub trait Device {
    fn read(&mut self, off: u64) -> Result<u64, BusError>;
    /// `mask`의 비트 i가 `data`의 바이트 i(비트 8i..8i+8)를 쓴다. 옥타 쓰기는 0xff
    fn write(&mut self, off: u64, data: u64, mask: u8) -> Result<(), BusError>;
}

pub struct SystemBus {
    pub ram: Ram,
    pub rom: BootRom,
    /// boot 겹침(sys.boot), FAULT·OFF·BEEP
    pub sys: SysControl,
    pub timer: Timer,
    pub console: Console,
    pub sd: SdSpi,
    pub frame: FrameConvert,
    /// 렌더 가속기. 넣은 명령을 곧바로 frame의 원본 창에 그린다
    pub render: RenderAccel,
    pub hdmi: Hdmi,
    pub opl: Opl,
    pub mixer: Mixer,
    pub usb: UsbHid,
    /// 소리 스레드로 보내는 채널(효과음 버퍼, 비프). OPL은 opl.audio로 따로 보낸다
    pub audio: Option<Sender<AudioEvent>>,
    /// RAM·MMIO 접근 수(stats 기능)
    #[cfg(feature = "stats")]
    pub stats: crate::stats::BusStats,
}

impl SystemBus {
    pub fn new(mem_size: u64, rom: BootRom, sd: SdSpi) -> SystemBus {
        SystemBus {
            ram: Ram::new(mem_size),
            rom,
            sys: SysControl::new(),
            timer: Timer::new(),
            console: Console::new(),
            sd,
            frame: FrameConvert::new(),
            render: RenderAccel::new(),
            hdmi: Hdmi::new(),
            opl: Opl::new(),
            mixer: Mixer::new(),
            usb: UsbHid::new(None),
            audio: None,
            #[cfg(feature = "stats")]
            stats: crate::stats::BusStats::new(),
        }
    }

    /// 소리 연결: OPL 쓰기, 효과음 버퍼, 비프를 `tx`로 보낸다
    pub fn connect_audio(&mut self, tx: Sender<AudioEvent>) {
        self.opl.audio = Some(tx.clone());
        self.audio = Some(tx);
    }

    /// 효과음 버퍼(16비트 스테레오, 빅엔디언)를 RAM에서 읽는다
    fn read_sfx(&self, address: u64, length: u64) -> Vec<(i16, i16)> {
        let mut bytes = vec![0u8; (length & !3) as usize];
        self.ram.copy_out(address, &mut bytes);
        bytes.chunks_exact(4).map(|c| (i16::from_be_bytes([c[0], c[1]]), i16::from_be_bytes([c[2], c[3]]))).collect()
    }

    /// RAM 주소인지(boot=1이면 [0, 2^16)은 부트 ROM이다)
    #[inline]
    fn is_ram(&self, addr: u64) -> bool {
        addr < self.ram.size() && (addr >= BOOT_WINDOW || !self.sys.boot)
    }

    /// 주소가 MMIO면 그 오프셋
    fn mmio_offset(&self, addr: u64) -> Option<u64> {
        if addr >> 48 == 1 {
            Some(addr - MMIO_BASE)
        } else if self.sys.boot && addr < BOOT_WINDOW {
            Some(addr)
        } else {
            None
        }
    }

    fn device(&mut self, target: Target) -> &mut dyn Device {
        match target {
            Target::Rom => &mut self.rom,
            Target::Sys => &mut self.sys,
            Target::Timer => &mut self.timer,
            Target::Console => &mut self.console,
            Target::Sd => &mut self.sd,
            Target::Frame => &mut self.frame,
            Target::Render => &mut self.render,
            Target::Hdmi => &mut self.hdmi,
            Target::Opl => &mut self.opl,
            Target::Mixer => &mut self.mixer,
            Target::Usb => &mut self.usb,
        }
    }

    fn mmio_read(&mut self, offset: u64) -> Result<u64, BusError> {
        let (target, off) = map::decode(offset).ok_or(BusError)?;
        #[cfg(feature = "stats")]
        {
            self.stats.mmio_read[target as usize] += 1;
        }
        self.device(target).read(off)
    }

    fn mmio_write(&mut self, offset: u64, data: u64, mask: u8) -> Result<(), BusError> {
        let (target, off) = map::decode(offset).ok_or(BusError)?;
        #[cfg(feature = "stats")]
        {
            self.stats.mmio_write[target as usize] += 1;
        }
        if mask != 0xff && !map::accepts_partial(target) {
            return Err(BusError);
        }
        self.device(target).write(off, data, mask)?;
        // 프레임 변환 시작: HDMI에 다음 출력 버퍼의 프레임을 요청한다(화면은 표시할 때 합친다)
        if target == Target::Frame && self.frame.take_start() {
            let (address, picture) = self.frame.convert(&self.ram);
            self.hdmi.present(address, picture);
        }
        // 렌더 명령: RAM의 텍스처로 원본 창에 그린다
        if target == Target::Render {
            self.render.draw(&self.ram, self.frame.screen_mut());
        }
        // 효과음 재생 요청과 비프는 소리 스레드로
        if let Some(tx) = &self.audio {
            if target == Target::Mixer {
                if let Some(b) = self.mixer.take_started() {
                    let _ = tx.send(AudioEvent::Sfx(self.read_sfx(b.address, b.length), b.rate as u32));
                }
            }
            if target == Target::Sys {
                if let Some((count, heartbeat)) = self.sys.take_beep() {
                    let _ = tx.send(AudioEvent::Heartbeat(heartbeat));
                    if count != 0 {
                        let _ = tx.send(AudioEvent::Beep(count));
                    }
                }
            }
        }
        Ok(())
    }
}

/// 옥타 안에서 `addr`의 `size` 바이트 값이 차지하는 (오른쪽 시프트, 바이트 마스크)
fn lane(addr: u64, size: Size) -> (u32, u8) {
    let n = size.bytes() as u32;
    let first = (addr & 7) as u32; // 옥타 안 첫 바이트(0이 최상위)
    let shift = 8 * (8 - first - n);
    let mask = (((1u16 << n) - 1) << (8 - first - n)) as u8;
    (shift, mask)
}

impl Bus for SystemBus {
    /// boot=1이면 [0, 2^16)이 부트 ROM, 0이면 RAM이다
    #[inline]
    fn code_generation(&self) -> u64 {
        self.sys.boot as u64
    }

    /// 시스템 제어 이벤트(꺼짐·폴트)
    #[inline]
    fn pending(&self) -> bool {
        self.sys.has_event()
    }

    fn ram_view(&mut self) -> Option<RamView> {
        Some(RamView { chunks: self.ram.chunk_table(), size: self.ram.size(), boot: &self.sys.boot as *const bool as u64 })
    }

    fn fetch(&mut self, addr: u64) -> Result<u32, BusError> {
        #[cfg(feature = "stats")]
        {
            self.stats.fetch += 1;
        }
        self.load(addr, Size::Tetra).map(|v| v as u32)
    }

    // RAM을 먼저 본다. CPU 접근은 크기에 맞춰 정렬되어 있고 RAM 크기는 8의 배수라, 주소가 RAM 안이면 접근 전체가 RAM 안이다
    #[inline]
    fn load(&mut self, addr: u64, size: Size) -> Result<u64, BusError> {
        if self.is_ram(addr) {
            #[cfg(feature = "stats")]
            {
                self.stats.ram_load += 1;
            }
            return Ok(self.ram.read(addr, size.bytes()));
        }
        let offset = self.mmio_offset(addr).ok_or(BusError)?;
        let octa = self.mmio_read(offset & !7)?;
        let (shift, _) = lane(addr, size);
        let bits = 8 * size.bytes() as u32;
        Ok(if bits == 64 { octa } else { (octa >> shift) & ((1 << bits) - 1) })
    }

    #[inline]
    fn store(&mut self, addr: u64, size: Size, value: u64) -> Result<(), BusError> {
        if self.is_ram(addr) {
            #[cfg(feature = "stats")]
            {
                self.stats.ram_store += 1;
            }
            self.ram.write(addr, size.bytes(), value);
            return Ok(());
        }
        let offset = self.mmio_offset(addr).ok_or(BusError)?;
        let (shift, mask) = lane(addr, size);
        let data = if size == Size::Octa { value } else { (value & ((1 << (8 * size.bytes())) - 1)) << shift };
        self.mmio_write(offset & !7, data, mask)
    }
}
