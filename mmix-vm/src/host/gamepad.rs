//! 게임패드 입력(gilrs). 연결된 게임패드를 모두 OR로 합쳐 조이스틱 입력으로 넘긴다.
//!   십자키·왼쪽 스틱 = 스틱, South A, East B, West C, North D, L1 W, R1 X, L2 Y, R2 Z, Start P, Select M

use super::{Shared, Source, input};
use gilrs::{Axis, Button, Gilrs};

/// 스틱을 기울였다고 볼 값
const DEAD: f32 = 0.5;

const BUTTONS: [(Button, u32); 14] = [
    (Button::DPadLeft, input::LEFT),
    (Button::DPadRight, input::RIGHT),
    (Button::DPadUp, input::UP),
    (Button::DPadDown, input::DOWN),
    (Button::South, input::A),
    (Button::East, input::B),
    (Button::West, input::C),
    (Button::North, input::D),
    (Button::LeftTrigger, input::W),
    (Button::RightTrigger, input::X),
    (Button::LeftTrigger2, input::Y),
    (Button::RightTrigger2, input::Z),
    (Button::Start, input::P),
    (Button::Select, input::M),
];

pub struct Gamepads {
    gilrs: Gilrs,
}

impl Gamepads {
    pub fn new() -> Result<Gamepads, String> {
        Gilrs::new().map(|gilrs| Gamepads { gilrs }).map_err(|e| e.to_string())
    }

    /// 쌓인 이벤트를 비우고 지금 상태를 `shared`에 쓴다
    pub fn poll(&mut self, shared: &Shared) {
        while self.gilrs.next_event().is_some() {}
        let mut bits = 0;
        for (_, pad) in self.gilrs.gamepads() {
            bits |= BUTTONS.iter().filter(|(b, _)| pad.is_pressed(*b)).fold(0, |v, (_, m)| v | m);
            let (x, y) = (pad.value(Axis::LeftStickX), pad.value(Axis::LeftStickY));
            if x <= -DEAD {
                bits |= input::LEFT;
            }
            if x >= DEAD {
                bits |= input::RIGHT;
            }
            // gilrs의 Y축은 위가 양수다
            if y >= DEAD {
                bits |= input::UP;
            }
            if y <= -DEAD {
                bits |= input::DOWN;
            }
        }
        shared.set_input(Source::Gamepad, bits);
    }
}
