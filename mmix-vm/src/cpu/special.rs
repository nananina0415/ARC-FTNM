//! 특수 레지스터 번호(GET/PUT의 번호, `Cpu::g`의 첨자)

pub const RB: usize = 0;
pub const RD: usize = 1;
pub const RE: usize = 2;
pub const RH: usize = 3;
pub const RJ: usize = 4;
pub const RM: usize = 5;
pub const RR: usize = 6;
pub const RBB: usize = 7;
pub const RC: usize = 8;
pub const RN: usize = 9;
pub const RO: usize = 10;
pub const RS: usize = 11;
pub const RI: usize = 12;
pub const RT: usize = 13;
pub const RTT: usize = 14;
pub const RK: usize = 15;
pub const RQ: usize = 16;
pub const RU: usize = 17;
pub const RV: usize = 18;
pub const RG: usize = 19;
pub const RL: usize = 20;
pub const RA: usize = 21;
pub const RF: usize = 22;
pub const RP: usize = 23;
pub const RW: usize = 24;
pub const RX: usize = 25;
pub const RY: usize = 26;
pub const RZ: usize = 27;
pub const RWW: usize = 28;
pub const RXX: usize = 29;
pub const RYY: usize = 30;
pub const RZZ: usize = 31;

pub const NAMES: [&str; 32] = [
    "rB", "rD", "rE", "rH", "rJ", "rM", "rR", "rBB", "rC", "rN", "rO", "rS", "rI", "rT", "rTT", "rK", "rQ", "rU", "rV", "rG",
    "rL", "rA", "rF", "rP", "rW", "rX", "rY", "rZ", "rWW", "rXX", "rYY", "rZZ",
];

/// 산술 예외 비트. rA의 enable 비트 위치(이벤트 비트는 8비트 아래)이고, H는 TRIP 명령이다.
pub mod exc {
    pub const X: u32 = 1 << 8; // 부동소수점 부정확
    pub const Z: u32 = 1 << 9; // 부동소수점 0으로 나눔
    pub const U: u32 = 1 << 10; // 부동소수점 언더플로
    pub const O: u32 = 1 << 11; // 부동소수점 오버플로
    pub const I: u32 = 1 << 12; // 부동소수점 무효 연산
    pub const W: u32 = 1 << 13; // 부동소수점→정수 오버플로
    pub const V: u32 = 1 << 14; // 정수 오버플로
    pub const D: u32 = 1 << 15; // 정수 나눗셈 검사
    pub const H: u32 = 1 << 16; // TRIP
}

/// rA의 반올림 모드(비트 16..18)와 FSQRT·FINT·FIX·FLOT 계열 Y 필드의 값
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Round {
    Off = 1,
    Up = 2,
    Down = 3,
    Near = 4,
}

impl Round {
    /// rA 값의 반올림 모드. 비트 16..18이 0이면 Near다
    pub fn from_ra(ra: u64) -> Round {
        match (ra >> 16) & 3 {
            1 => Round::Off,
            2 => Round::Up,
            3 => Round::Down,
            _ => Round::Near,
        }
    }

    /// Y 필드(1~4)의 반올림 모드. 0이면 `None`(rA를 따른다)
    pub fn from_field(y: u64) -> Option<Round> {
        match y {
            1 => Some(Round::Off),
            2 => Some(Round::Up),
            3 => Some(Round::Down),
            4 => Some(Round::Near),
            _ => None,
        }
    }
}
