//! Linux 키오스크 화면·입력. 창 시스템 없이 DRM/KMS 덤 버퍼에 화면을 내고 evdev로 키보드·게임패드를 읽는다.
//!   화면: 연결된 첫 커넥터의 640×480 모드(없으면 첫 모드)에 정수 배율로 가운데 맞춘다. 장치는 MMIX_DRM(기본 /dev/dri/card0)
//!   입력: 키보드(방향키, A~Z·P·M 글자 키), 조이스틱 0079:0006(drivers/usb-joystick-arc-968/README.md 배치),
//!         그 밖의 게임패드(BTN_SOUTH 등 표준 배치, 왼쪽 스틱·HAT). 2초마다 장치를 다시 찾는다.

#[cfg(not(target_os = "linux"))]
compile_error!("kiosk 기능은 Linux에서만 빌드한다");

use super::{HEIGHT, Shared, Source, WIDTH, input};
use drm::buffer::DrmFourcc;
use drm::control::{Device as ControlDevice, connector};
use evdev::{AbsoluteAxisCode, KeyCode};
use std::os::fd::{AsFd, BorrowedFd};
use std::sync::Arc;
use std::sync::atomic::Ordering;
use std::time::{Duration, Instant};

struct Card(std::fs::File);

impl AsFd for Card {
    fn as_fd(&self) -> BorrowedFd<'_> {
        self.0.as_fd()
    }
}

impl drm::Device for Card {}
impl ControlDevice for Card {}

const KEYBOARD: [(KeyCode, u32); 14] = [
    (KeyCode::KEY_LEFT, input::LEFT),
    (KeyCode::KEY_RIGHT, input::RIGHT),
    (KeyCode::KEY_UP, input::UP),
    (KeyCode::KEY_DOWN, input::DOWN),
    (KeyCode::KEY_A, input::A),
    (KeyCode::KEY_B, input::B),
    (KeyCode::KEY_C, input::C),
    (KeyCode::KEY_D, input::D),
    (KeyCode::KEY_W, input::W),
    (KeyCode::KEY_X, input::X),
    (KeyCode::KEY_Y, input::Y),
    (KeyCode::KEY_Z, input::Z),
    (KeyCode::KEY_P, input::P),
    (KeyCode::KEY_M, input::M),
];

const GAMEPAD: [(KeyCode, u32); 14] = [
    (KeyCode::BTN_DPAD_LEFT, input::LEFT),
    (KeyCode::BTN_DPAD_RIGHT, input::RIGHT),
    (KeyCode::BTN_DPAD_UP, input::UP),
    (KeyCode::BTN_DPAD_DOWN, input::DOWN),
    (KeyCode::BTN_SOUTH, input::A),
    (KeyCode::BTN_EAST, input::B),
    (KeyCode::BTN_WEST, input::C),
    (KeyCode::BTN_NORTH, input::D),
    (KeyCode::BTN_TL, input::W),
    (KeyCode::BTN_TR, input::X),
    (KeyCode::BTN_TL2, input::Y),
    (KeyCode::BTN_TR2, input::Z),
    (KeyCode::BTN_START, input::P),
    (KeyCode::BTN_SELECT, input::M),
];

/// 조이스틱 0079:0006: HID 버튼 1~10이 BTN_TRIGGER(0x120)부터 차례로 들어온다
const ARCADE: [u32; 10] = [input::A, input::B, input::C, input::D, input::W, input::X, input::Y, input::Z, input::M, input::P];
const ARCADE_ID: (u16, u16) = (0x0079, 0x0006);

struct Inputs {
    devices: Vec<evdev::Device>,
    scanned: Instant,
}

impl Inputs {
    fn scan() -> Inputs {
        let devices = evdev::enumerate().map(|(_, d)| d).filter(|d| d.supported_keys().is_some()).collect();
        Inputs { devices, scanned: Instant::now() }
    }

    fn poll(&mut self) -> u32 {
        if self.scanned.elapsed() >= Duration::from_secs(2) {
            *self = Inputs::scan();
        }
        let mut bits = 0;
        for d in &self.devices {
            let Ok(keys) = d.get_key_state() else { continue };
            let id = d.input_id();
            if (id.vendor(), id.product()) == ARCADE_ID {
                for (i, b) in ARCADE.iter().enumerate() {
                    if keys.contains(KeyCode(0x120 + i as u16)) {
                        bits |= b;
                    }
                }
                // X축 = 위(최대)·아래(최소), Y축 = 왼쪽(최소)·오른쪽(최대)
                if let Ok(abs) = d.get_abs_state() {
                    let at = |c: AbsoluteAxisCode| {
                        let a = abs[c.0 as usize];
                        (a.value, a.minimum, a.maximum)
                    };
                    bits |= axis(at(AbsoluteAxisCode::ABS_X), input::DOWN, input::UP);
                    bits |= axis(at(AbsoluteAxisCode::ABS_Y), input::LEFT, input::RIGHT);
                }
                continue;
            }
            for (k, b) in KEYBOARD.iter().chain(GAMEPAD.iter()) {
                if keys.contains(*k) {
                    bits |= b;
                }
            }
            if d.supported_absolute_axes().is_some() {
                if let Ok(abs) = d.get_abs_state() {
                    let at = |c: AbsoluteAxisCode| {
                        let a = abs[c.0 as usize];
                        (a.value, a.minimum, a.maximum)
                    };
                    bits |= axis(at(AbsoluteAxisCode::ABS_X), input::LEFT, input::RIGHT);
                    bits |= axis(at(AbsoluteAxisCode::ABS_Y), input::UP, input::DOWN);
                    bits |= axis(at(AbsoluteAxisCode::ABS_HAT0X), input::LEFT, input::RIGHT);
                    bits |= axis(at(AbsoluteAxisCode::ABS_HAT0Y), input::UP, input::DOWN);
                }
            }
        }
        bits
    }
}

/// 축 (값, 최소, 최대)가 범위의 아래쪽 1/4이면 `low`, 위쪽 1/4이면 `high`
fn axis((value, min, max): (i32, i32, i32), low: u32, high: u32) -> u32 {
    let span = max as i64 - min as i64;
    if span <= 0 {
        return 0;
    }
    let v = value as i64 - min as i64;
    if v * 4 < span {
        low
    } else if v * 4 > span * 3 {
        high
    } else {
        0
    }
}

/// 기계가 멈출 때까지 화면을 갱신하고 입력을 읽는다
pub fn run(shared: Arc<Shared>) -> Result<(), String> {
    let path = std::env::var("MMIX_DRM").unwrap_or_else(|_| "/dev/dri/card0".to_string());
    let file = std::fs::OpenOptions::new().read(true).write(true).open(&path).map_err(|e| format!("{path}: {e}"))?;
    let card = Card(file);
    let res = card.resource_handles().map_err(|e| format!("DRM 자원: {e}"))?;
    let conn = res
        .connectors()
        .iter()
        .filter_map(|&h| card.get_connector(h, true).ok())
        .find(|c| c.state() == connector::State::Connected && !c.modes().is_empty())
        .ok_or("연결된 화면이 없다")?;
    let mode = *conn.modes().iter().find(|m| m.size() == (WIDTH as u16, HEIGHT as u16)).unwrap_or(&conn.modes()[0]);
    let encoder = conn.current_encoder().or_else(|| conn.encoders().first().copied()).ok_or("인코더가 없다")?;
    let crtc = card
        .get_encoder(encoder)
        .ok()
        .and_then(|e| e.crtc())
        .or_else(|| res.crtcs().first().copied())
        .ok_or("CRTC가 없다")?;
    let (w, h) = (mode.size().0 as u32, mode.size().1 as u32);
    let mut db = card.create_dumb_buffer((w, h), DrmFourcc::Xrgb8888, 32).map_err(|e| format!("덤 버퍼: {e}"))?;
    let fb = card.add_framebuffer(&db, 24, 32).map_err(|e| format!("프레임버퍼: {e}"))?;
    card.set_crtc(crtc, Some(fb), (0, 0), &[conn.handle()], Some(mode)).map_err(|e| format!("모드 설정: {e}"))?;
    let pitch = drm::buffer::Buffer::pitch(&db) as usize;
    let mut map = card.map_dumb_buffer(&mut db).map_err(|e| format!("덤 버퍼 매핑: {e}"))?;
    map.fill(0);

    // 정수 배율과 가운데 위치
    let scale = ((w as usize / WIDTH).min(h as usize / HEIGHT)).max(1);
    let (ox, oy) = ((w as usize).saturating_sub(WIDTH * scale) / 2, (h as usize).saturating_sub(HEIGHT * scale) / 2);
    let mut inputs = Inputs::scan();
    let mut serial = u64::MAX;
    let mut frame = vec![0u32; WIDTH * HEIGHT];
    while !shared.done.load(Ordering::Relaxed) {
        shared.set_input(Source::Keyboard, inputs.poll());
        let now = shared.frame_serial.load(Ordering::Acquire);
        if now != serial {
            serial = now;
            #[cfg(feature = "stats")]
            let start = std::time::Instant::now();
            shared.read_frame(&mut frame);
            for y in 0..HEIGHT {
                for sy in 0..scale {
                    let row = (oy + y * scale + sy) * pitch;
                    if row + (ox + WIDTH * scale) * 4 > map.len() {
                        continue;
                    }
                    for x in 0..WIDTH {
                        let px = frame[y * WIDTH + x].to_le_bytes();
                        for sx in 0..scale {
                            let o = row + (ox + x * scale + sx) * 4;
                            map[o..o + 4].copy_from_slice(&px);
                        }
                    }
                }
            }
            #[cfg(feature = "stats")]
            shared.count_present(start);
        }
        std::thread::sleep(Duration::from_millis(8));
    }
    Ok(())
}
