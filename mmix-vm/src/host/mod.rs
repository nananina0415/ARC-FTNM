//! 기계와 호스트(화면·입력·소리) 사이의 연결 지점. 계획은 mmix-vm/HOST_PLAN.md.

#[cfg(feature = "audio")]
pub mod audio;
#[cfg(feature = "desktop")]
pub mod desktop;
#[cfg(feature = "desktop")]
pub mod gamepad;
#[cfg(feature = "kiosk")]
pub mod kiosk;

use crate::machine::frame::Composite;
use std::sync::{Arc, Mutex};
use std::sync::atomic::{AtomicBool, AtomicU32, AtomicU64, Ordering};

pub const WIDTH: usize = 640;
pub const HEIGHT: usize = 480;

/// 입력 상태 비트. 0..10은 BUTTONS와 같은 배치(p는 누르고 있는 상태), 16..20은 스틱
pub mod input {
    pub const A: u32 = 1 << 0;
    pub const B: u32 = 1 << 1;
    pub const C: u32 = 1 << 2;
    pub const D: u32 = 1 << 3;
    pub const W: u32 = 1 << 4;
    pub const X: u32 = 1 << 5;
    pub const Y: u32 = 1 << 6;
    pub const Z: u32 = 1 << 7;
    pub const P: u32 = 1 << 8;
    pub const M: u32 = 1 << 9;
    pub const BUTTONS: u32 = 0x3ff;
    pub const LEFT: u32 = 1 << 16;
    pub const RIGHT: u32 = 1 << 17;
    pub const UP: u32 = 1 << 18;
    pub const DOWN: u32 = 1 << 19;
}

/// 입력 장치 종류마다 따로 쓰고 기계가 OR로 읽는다
#[derive(Clone, Copy)]
pub enum Source {
    Keyboard = 0,
    Gamepad = 1,
}

/// 기계 스레드가 넘긴 화면
enum Screen {
    /// 완성된 화소(640×480, 0x00RRGGBB)
    Pixels(Vec<u32>),
    /// 프레임 변환기의 프레임. 화면 스레드가 합친다
    Composite(Arc<Composite>),
}

/// 주 스레드(화면·입력)와 기계 스레드가 함께 쓰는 상태
pub struct Shared {
    /// 지금 화면
    screen: Mutex<Screen>,
    /// 화면을 새로 쓸 때마다 늘어난다
    pub frame_serial: AtomicU64,
    input: [AtomicU32; 2],
    /// 호스트가 끄기를 요청했다(창 닫기 등)
    pub quit: AtomicBool,
    /// 기계가 멈췄다(화면·입력 루프가 끝난다)
    pub done: AtomicBool,
    /// 화면 스레드가 새 프레임을 호스트 화면에 옮긴 횟수와 걸린 시간(stats 기능)
    #[cfg(feature = "stats")]
    pub presents: AtomicU64,
    #[cfg(feature = "stats")]
    pub present_ns: AtomicU64,
}

impl Shared {
    pub fn new() -> Shared {
        Shared {
            screen: Mutex::new(Screen::Pixels(vec![0; WIDTH * HEIGHT])),
            frame_serial: AtomicU64::new(0),
            input: [AtomicU32::new(0), AtomicU32::new(0)],
            quit: AtomicBool::new(false),
            done: AtomicBool::new(false),
            #[cfg(feature = "stats")]
            presents: AtomicU64::new(0),
            #[cfg(feature = "stats")]
            present_ns: AtomicU64::new(0),
        }
    }

    /// 화면 스레드의 프레임 옮기기 한 번(stats 기능)
    #[cfg(feature = "stats")]
    pub fn count_present(&self, since: std::time::Instant) {
        self.presents.fetch_add(1, Ordering::Relaxed);
        self.present_ns.fetch_add(since.elapsed().as_nanos() as u64, Ordering::Relaxed);
    }

    pub fn set_input(&self, source: Source, bits: u32) {
        self.input[source as usize].store(bits, Ordering::Relaxed);
    }

    pub fn input(&self) -> u32 {
        self.input.iter().fold(0, |v, a| v | a.load(Ordering::Relaxed))
    }

    /// 완성된 화소를 `fill`로 채워 넘긴다
    pub fn publish_pixels(&self, fill: impl FnOnce(&mut [u32])) {
        let mut screen = self.screen.lock().unwrap();
        if !matches!(*screen, Screen::Pixels(_)) {
            *screen = Screen::Pixels(vec![0; WIDTH * HEIGHT]);
        }
        if let Screen::Pixels(p) = &mut *screen {
            fill(p);
        }
        drop(screen);
        self.frame_serial.fetch_add(1, Ordering::Release);
    }

    /// 프레임 변환기의 프레임을 넘긴다
    pub fn publish_composite(&self, picture: Arc<Composite>) {
        *self.screen.lock().unwrap() = Screen::Composite(picture);
        self.frame_serial.fetch_add(1, Ordering::Release);
    }

    /// 지금 화면을 `out`(640×480, 0x00RRGGBB)에 쓴다. 변환기의 프레임은 여기서 합친다
    pub fn read_frame(&self, out: &mut [u32]) {
        let screen = self.screen.lock().unwrap();
        match &*screen {
            Screen::Pixels(p) => out.copy_from_slice(p),
            Screen::Composite(c) => {
                let c = c.clone();
                drop(screen);
                c.compose(out);
            }
        }
    }
}

impl Default for Shared {
    fn default() -> Self {
        Shared::new()
    }
}

/// 기계가 소리 스레드에 보내는 일
#[derive(Debug)]
pub enum AudioEvent {
    /// OPL3 레지스터 쓰기(9비트 주소)
    Opl(u16, u8),
    /// 효과음 버퍼: 스테레오 샘플과 샘플레이트(Hz)
    Sfx(Vec<(i16, i16)>, u32),
    /// SysControl BEEP: n번 울리기(완료음)
    Beep(u8),
    /// 동작 중 비프 켜기·끄기
    Heartbeat(bool),
}
