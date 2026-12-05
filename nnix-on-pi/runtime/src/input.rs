//! 입력(evdev). mmix-vm 키오스크(mmix-vm/src/host/kiosk.rs)와 같은 배치로 키보드·조이스틱·게임패드를 읽어
//! nnix 조이스틱 상태(kernel/device/usb.h joystick_t)로 돌려준다.
//!   키보드: 방향키, A~Z·P·M 글자 키. 조이스틱 0079:0006: drivers/usb-joystick-arc-968/README.md 배치.
//!   그 밖의 게임패드: BTN_SOUTH 등 표준 배치, 왼쪽 스틱·HAT. 2초마다 장치를 다시 찾는다.
//! 축은 왼쪽·위가 -128, 오른쪽·아래가 127(drivers/PA100T-EDU/usb.c). P는 누르고 있는 동안이 아니라 뗀 뒤 처음 읽을 때 한 번만 켠다.
//! P를 3초 누르면 파이를 다시 켠다(FPGA는 같은 누름에 꺼진다, mmix-fpga/pseudo/power/power.pseudo). 이 누름은 앱에 넘기지 않는다.
//! 이 프로세스의 첫 화면이 나가기 전에는 입력을 넘기지 않고, 첫 화면 뒤 처음 읽을 때 눌려 있던 버튼·방향은 뗄 때까지 넘기지 않는다
//! (앞 프로세스에서 누른 버튼이 메뉴·앱의 새 누름으로 읽히지 않게 한다).

use crate::video;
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

/// P를 이만큼 누르면 다시 켠다(mmix-vm P_HOLD와 같다)
const P_HOLD: Duration = Duration::from_secs(3);

struct Inputs {
    devices: Vec<evdev::Device>,
    scanned: Instant,
    /// P를 누르기 시작한 때. 떼고 있으면 None
    p_since: Option<Instant>,
    /// 다시 켜기에 쓴 누름이라 뗄 때 P를 넘기지 않는다
    p_consumed: bool,
    /// 직전에 넘긴 상태에서 P가 눌려 있었는지
    p_held: bool,
    /// 넘기지 않는 버튼·방향(첫 화면 전부터 눌려 있어 아직 떼지 않은 것)
    blocked: u32,
    /// 첫 화면이 나간 뒤 한 번이라도 읽었는지
    read_after_shown: bool,
    /// 마지막으로 기록한 (raw, blocked, buttons, shown). NNIX_TRACE가 있을 때만 쓴다
    traced: Option<(u32, u32, u32, bool)>,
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
    let inputs = guard.get_or_insert_with(|| Inputs {
        devices: scan(),
        scanned: Instant::now(),
        p_since: None,
        p_consumed: false,
        p_held: false,
        blocked: 0,
        read_after_shown: false,
        traced: None,
    });
    if inputs.scanned.elapsed() >= Duration::from_secs(2) {
        inputs.devices = scan();
        inputs.scanned = Instant::now();
    }
    let raw = read_bits(&inputs.devices);
    // P 3초 누름은 화면과 무관하게 실제 누름으로 잰다
    if raw & P != 0 {
        let since = *inputs.p_since.get_or_insert_with(Instant::now);
        if !inputs.p_consumed && since.elapsed() >= P_HOLD {
            inputs.p_consumed = true;
            reboot();
        }
    } else {
        inputs.p_since = None;
    }
    // 첫 화면이 나가기 전의 누름과, 첫 화면 뒤 처음 읽을 때 눌려 있던 버튼은 뗄 때까지 넘기지 않는다.
    // 장치를 아무도 열지 않은 동안(앞 프로세스가 끝난 뒤) 커널은 뗌을 받지 못해 누름 상태가 남아 있을 수 있다
    if video::shown() && inputs.read_after_shown {
        inputs.blocked &= raw;
    } else {
        inputs.blocked = raw;
        inputs.read_after_shown = video::shown();
    }
    let bits = raw & !inputs.blocked;
    let p_now = bits & P != 0;
    let released = inputs.p_held && !p_now && !inputs.p_consumed;
    inputs.p_held = p_now;
    if raw & P == 0 {
        inputs.p_consumed = false;
    }
    let x = if bits & LEFT != 0 { -128 } else if bits & RIGHT != 0 { 127 } else { 0 };
    let y = if bits & UP != 0 { -128 } else if bits & DOWN != 0 { 127 } else { 0 };
    let buttons = (bits & 0x3ff & !P) | if released { P } else { 0 };
    let state = (raw, inputs.blocked, buttons, video::shown());
    if crate::trace::on() && inputs.traced != Some(state) {
        inputs.traced = Some(state);
        crate::trace::log(format_args!(
            "입력 raw={raw:#x} blocked={:#x} buttons={buttons:#x} shown={}",
            state.1, state.3
        ));
    }
    (x, y, buttons)
}

/// 파일 시스템을 비우고 파이를 다시 켠다(busybox reboot: init이 서비스를 멈추고 다시 켠다)
fn reboot() {
    unsafe { libc::sync() };
    if let Err(e) = std::process::Command::new("/sbin/reboot").status() {
        eprintln!("nnix-pi: 다시 켜지 못했다: {e}");
    }
}