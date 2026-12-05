//! 입력(evdev). mmix-vm 키오스크(mmix-vm/src/host/kiosk.rs)와 같은 배치로 키보드·조이스틱·게임패드를 읽어
//! nnix 조이스틱 상태(kernel/device/usb.h joystick_t)로 돌려준다.
//!   키보드: 방향키, A~Z·P·M 글자 키. 조이스틱 0079:0006: drivers/usb-joystick-arc-968/README.md 배치.
//!   그 밖의 게임패드: BTN_SOUTH 등 표준 배치, 왼쪽 스틱·HAT. 2초마다 장치를 다시 찾는다.
//! 축은 왼쪽·위가 -128, 오른쪽·아래가 127(drivers/PA100T-EDU/usb.c). P는 누르고 있는 동안이 아니라 뗀 뒤 처음 읽을 때 한 번만 켠다.

use evdev::{AbsoluteAxisCode, KeyCode};
use std::sync::Mutex;
use std::time::{Duration, Instant};

const A: u32 = 1 << 0;
const B: u32 = 1 << 1;
const C: u32 = 1 << 2;
const D: u32 = 1 << 3;
const W: u32 = 1 << 4;
const X: u32 = 1 << 5;
const Y: u32 = 1 << 6;
const Z: u32 = 1 << 7;
const P: u32 = 1 << 8;
const M: u32 = 1 << 9;
const LEFT: u32 = 1 << 16;
const RIGHT: u32 = 1 << 17;
const UP: u32 = 1 << 18;
const DOWN: u32 = 1 << 19;

const KEYBOARD: [(KeyCode, u32); 14] = [
    (KeyCode::KEY_LEFT, LEFT),
    (KeyCode::KEY_RIGHT, RIGHT),
    (KeyCode::KEY_UP, UP),
    (KeyCode::KEY_DOWN, DOWN),
    (KeyCode::KEY_A, A),
    (KeyCode::KEY_B, B),
    (KeyCode::KEY_C, C),
    (KeyCode::KEY_D, D),
    (KeyCode::KEY_W, W),
    (KeyCode::KEY_X, X),
    (KeyCode::KEY_Y, Y),
    (KeyCode::KEY_Z, Z),
    (KeyCode::KEY_P, P),
    (KeyCode::KEY_M, M),
];

const GAMEPAD: [(KeyCode, u32); 14] = [
    (KeyCode::BTN_DPAD_LEFT, LEFT),
    (KeyCode::BTN_DPAD_RIGHT, RIGHT),
    (KeyCode::BTN_DPAD_UP, UP),
    (KeyCode::BTN_DPAD_DOWN, DOWN),
    (KeyCode::BTN_SOUTH, A),
    (KeyCode::BTN_EAST, B),
    (KeyCode::BTN_WEST, C),
    (KeyCode::BTN_NORTH, D),
    (KeyCode::BTN_TL, W),
    (KeyCode::BTN_TR, X),
    (KeyCode::BTN_TL2, Y),
    (KeyCode::BTN_TR2, Z),
    (KeyCode::BTN_START, P),
    (KeyCode::BTN_SELECT, M),
];

/// 조이스틱 0079:0006: HID 버튼 1~10이 BTN_TRIGGER(0x120)부터 차례로 들어온다
const ARCADE: [u32; 10] = [A, B, C, D, W, X, Y, Z, M, P];
const ARCADE_ID: (u16, u16) = (0x0079, 0x0006);

struct Inputs {
    devices: Vec<evdev::Device>,
    scanned: Instant,
    /// 직전에 P를 누르고 있었는지
    p_held: bool,
}

static INPUTS: Mutex<Option<Inputs>> = Mutex::new(None);

fn scan() -> Vec<evdev::Device> {
    evdev::enumerate().map(|(_, d)| d).filter(|d| d.supported_keys().is_some()).collect()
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

fn read_bits(devices: &[evdev::Device]) -> u32 {
    let mut bits = 0;
    for d in devices {
        let Ok(keys) = d.get_key_state() else { continue };
        let id = d.input_id();
        let abs = d.get_abs_state().ok();
        let at = |c: AbsoluteAxisCode| {
            abs.as_ref().map(|a| {
                let a = a[c.0 as usize];
                (a.value, a.minimum, a.maximum)
            })
            .unwrap_or((0, 0, 0))
        };
        if (id.vendor(), id.product()) == ARCADE_ID {
            for (i, b) in ARCADE.iter().enumerate() {
                if keys.contains(KeyCode(0x120 + i as u16)) {
                    bits |= b;
                }
            }
            // X축 = 위(최대)·아래(최소), Y축 = 왼쪽(최소)·오른쪽(최대)
            bits |= axis(at(AbsoluteAxisCode::ABS_X), DOWN, UP);
            bits |= axis(at(AbsoluteAxisCode::ABS_Y), LEFT, RIGHT);
            continue;
        }
        for (k, b) in KEYBOARD.iter().chain(GAMEPAD.iter()) {
            if keys.contains(*k) {
                bits |= b;
            }
        }
        if d.supported_absolute_axes().is_some() {
            bits |= axis(at(AbsoluteAxisCode::ABS_X), LEFT, RIGHT);
            bits |= axis(at(AbsoluteAxisCode::ABS_Y), UP, DOWN);
            bits |= axis(at(AbsoluteAxisCode::ABS_HAT0X), LEFT, RIGHT);
            bits |= axis(at(AbsoluteAxisCode::ABS_HAT0Y), UP, DOWN);
        }
    }
    bits
}

/// (axis_x, axis_y, buttons)
pub fn joystick() -> (i32, i32, u32) {
    let mut guard = INPUTS.lock().unwrap();
    let inputs = guard.get_or_insert_with(|| Inputs { devices: scan(), scanned: Instant::now(), p_held: false });
    if inputs.scanned.elapsed() >= Duration::from_secs(2) {
        inputs.devices = scan();
        inputs.scanned = Instant::now();
    }
    let bits = read_bits(&inputs.devices);
    let p_now = bits & P != 0;
    let released = inputs.p_held && !p_now;
    inputs.p_held = p_now;
    let x = if bits & LEFT != 0 { -128 } else if bits & RIGHT != 0 { 127 } else { 0 };
    let y = if bits & UP != 0 { -128 } else if bits & DOWN != 0 { 127 } else { 0 };
    let buttons = (bits & 0x3ff & !P) | if released { P } else { 0 };
    (x, y, buttons)
}
