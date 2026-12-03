//! 데스크톱 화면·입력(minifb): 640×480 창(정수 배율)에 화면을 내고 키보드와 게임패드(gamepad.rs)를 조이스틱 입력으로 넘긴다.
//!   방향키 = 스틱, A B C D W X Y Z P M 글자 키 = 같은 이름의 버튼. 창을 닫으면 끄기를 요청한다.

use super::gamepad::Gamepads;
use super::{HEIGHT, Shared, Source, WIDTH, input};
use minifb::{Key, Scale, Window, WindowOptions};
use std::sync::Arc;
use std::sync::atomic::Ordering;

const KEYS: [(Key, u32); 14] = [
    (Key::Left, input::LEFT),
    (Key::Right, input::RIGHT),
    (Key::Up, input::UP),
    (Key::Down, input::DOWN),
    (Key::A, input::A),
    (Key::B, input::B),
    (Key::C, input::C),
    (Key::D, input::D),
    (Key::W, input::W),
    (Key::X, input::X),
    (Key::Y, input::Y),
    (Key::Z, input::Z),
    (Key::P, input::P),
    (Key::M, input::M),
];

/// 창 배율(1, 2, 4)
pub fn scale(n: usize) -> Option<Scale> {
    match n {
        1 => Some(Scale::X1),
        2 => Some(Scale::X2),
        4 => Some(Scale::X4),
        _ => None,
    }
}

/// 기계가 멈추거나 창이 닫힐 때까지 화면을 갱신하고 키보드를 읽는다
pub fn run(shared: Arc<Shared>, scale: Scale) -> Result<(), String> {
    let opts = WindowOptions { scale, ..WindowOptions::default() };
    let mut window = Window::new("mmix-vm", WIDTH, HEIGHT, opts).map_err(|e| e.to_string())?;
    window.set_target_fps(60);
    // 게임패드를 쓸 수 없으면 키보드만 쓴다
    let mut pads = Gamepads::new().map_err(|e| eprintln!("mmix-vm: 게임패드를 쓸 수 없다: {e}")).ok();
    let mut buffer = vec![0u32; WIDTH * HEIGHT];
    let mut serial = u64::MAX;
    while window.is_open() && !shared.done.load(Ordering::Relaxed) {
        let bits = KEYS.iter().filter(|(k, _)| window.is_key_down(*k)).fold(0, |v, (_, b)| v | b);
        shared.set_input(Source::Keyboard, bits);
        if let Some(p) = &mut pads {
            p.poll(&shared);
        }
        let now = shared.frame_serial.load(Ordering::Acquire);
        if now != serial {
            #[cfg(feature = "stats")]
            let start = std::time::Instant::now();
            buffer.copy_from_slice(&shared.frame.lock().unwrap());
            serial = now;
            #[cfg(feature = "stats")]
            shared.count_present(start);
        }
        window.update_with_buffer(&buffer, WIDTH, HEIGHT).map_err(|e| e.to_string())?;
    }
    shared.quit.store(true, Ordering::Relaxed);
    Ok(())
}
