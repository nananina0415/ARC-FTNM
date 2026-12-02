//! 하드웨어 FPU 연산. 연산 하나마다 "반올림 모드 설정 → 연산 → 예외 플래그 읽기 → 원래 모드 복구"를 asm 한 덩어리로 한다.
//! 컴파일러는 부동소수점 환경이 기본값이라고 가정하므로, 모드를 바꾼 상태가 asm 밖으로 새지 않게 한다.
//!   x86-64: MXCSR의 RC(비트 13..15)와 플래그(PE 비트 5, OE 비트 3). FINT는 SSE4.1 `roundsd`를 쓴다.
//!   AArch64: FPCR의 RMode(비트 22..24)와 FPSR 플래그(IXC 비트 4, OFC 비트 2).
//! MMIX와 다른 하드웨어 동작(NaN, 무효 연산 결과, 오버플로 값, 언더플로 판정)은 호출하는 쪽(float.rs)이 맞춘다.

use super::special::Round;

#[cfg(not(any(target_arch = "x86_64", target_arch = "aarch64")))]
compile_error!("mmix-vm의 부동소수점은 x86-64와 AArch64만 지원한다");

/// 하드웨어가 알린 예외 중 MMIX 처리에 쓰는 것
#[derive(Clone, Copy, Debug, Default)]
pub struct Hw {
    pub inexact: bool,
    pub overflow: bool,
}

#[cfg(target_arch = "x86_64")]
mod arch {
    use super::{Hw, Round};
    use core::arch::asm;

    fn rc(r: Round) -> u32 {
        let bits = match r {
            Round::Near => 0,
            Round::Down => 1,
            Round::Up => 2,
            Round::Off => 3,
        };
        bits << 13
    }

    fn hw(csr: u32) -> Hw {
        Hw { inexact: csr & 0x20 != 0, overflow: csr & 0x08 != 0 }
    }

    /// MXCSR의 RC를 바꾸고 플래그를 지운 뒤 `$body`를 실행하고, 그때의 MXCSR을 읽어 원래 값으로 돌린다
    macro_rules! with_mode {
        ($r:expr, $body:literal, $($operands:tt)*) => {{
            let mut csr = [0u32; 2];
            unsafe {
                asm!(
                    "stmxcsr [{csr}]",
                    "mov {t:e}, [{csr}]",
                    "and {t:e}, 0xFFFF9FC0",
                    "or {t:e}, {rc:e}",
                    "mov [{csr} + 4], {t:e}",
                    "ldmxcsr [{csr} + 4]",
                    $body,
                    "stmxcsr [{csr} + 4]",
                    "ldmxcsr [{csr}]",
                    csr = in(reg) csr.as_mut_ptr(),
                    t = out(reg) _,
                    rc = in(reg) rc($r),
                    $($operands)*
                    options(nostack),
                );
            }
            hw(csr[1])
        }};
    }

    macro_rules! binary {
        ($name:ident, $ins:literal) => {
            pub fn $name(a: f64, b: f64, r: Round) -> (f64, Hw) {
                let mut x = a;
                let h = with_mode!(r, $ins, x = inout(xmm_reg) x, b = in(xmm_reg) b,);
                (x, h)
            }
        };
    }

    binary!(add, "addsd {x}, {b}");
    binary!(mul, "mulsd {x}, {b}");
    binary!(div, "divsd {x}, {b}");

    pub fn sqrt(a: f64, r: Round) -> (f64, Hw) {
        let mut x = a;
        let h = with_mode!(r, "sqrtsd {x}, {x}", x = inout(xmm_reg) x,);
        (x, h)
    }

    /// 정수로 반올림. imm 12 = MXCSR의 RC를 쓰고 부정확 예외를 내지 않는다
    pub fn round_int(a: f64, r: Round) -> (f64, Hw) {
        let mut x = a;
        let h = with_mode!(r, "roundsd {x}, {x}, 12", x = inout(xmm_reg) x,);
        (x, h)
    }

    pub fn i64_to_f64(i: i64, r: Round) -> (f64, Hw) {
        let x: f64;
        let h = with_mode!(r, "cvtsi2sd {x}, {i}", x = out(xmm_reg) x, i = in(reg) i,);
        (x, h)
    }

    pub fn i64_to_f32(i: i64, r: Round) -> (f32, Hw) {
        let x: f32;
        let h = with_mode!(r, "cvtsi2ss {x}, {i}", x = out(xmm_reg) x, i = in(reg) i,);
        (x, h)
    }

    pub fn f64_to_f32(a: f64, r: Round) -> (f32, Hw) {
        let x: f32;
        let h = with_mode!(r, "cvtsd2ss {x}, {a}", x = out(xmm_reg) x, a = in(xmm_reg) a,);
        (x, h)
    }
}

#[cfg(target_arch = "aarch64")]
mod arch {
    use super::{Hw, Round};
    use core::arch::asm;

    fn rmode(r: Round) -> u64 {
        let bits = match r {
            Round::Near => 0,
            Round::Up => 1,
            Round::Down => 2,
            Round::Off => 3,
        };
        bits << 22
    }

    fn hw(fpsr: u64) -> Hw {
        Hw { inexact: fpsr & 0x10 != 0, overflow: fpsr & 0x04 != 0 }
    }

    /// FPCR의 RMode를 바꾸고 FPSR을 지운 뒤 `$body`를 실행하고, FPSR을 읽어 FPCR을 원래 값으로 돌린다
    macro_rules! with_mode {
        ($r:expr, $body:literal, $($operands:tt)*) => {{
            let fpsr: u64;
            unsafe {
                asm!(
                    "mrs {save}, fpcr",
                    "bic {t}, {save}, #0xC00000",
                    "orr {t}, {t}, {rm}",
                    "msr fpcr, {t}",
                    "msr fpsr, xzr",
                    $body,
                    "mrs {fpsr}, fpsr",
                    "msr fpcr, {save}",
                    save = out(reg) _,
                    t = out(reg) _,
                    rm = in(reg) rmode($r),
                    fpsr = out(reg) fpsr,
                    $($operands)*
                    options(nostack),
                );
            }
            hw(fpsr)
        }};
    }

    macro_rules! binary {
        ($name:ident, $ins:literal) => {
            pub fn $name(a: f64, b: f64, r: Round) -> (f64, Hw) {
                let mut x = a;
                let h = with_mode!(r, $ins, x = inout(vreg) x, b = in(vreg) b,);
                (x, h)
            }
        };
    }

    binary!(add, "fadd {x:d}, {x:d}, {b:d}");
    binary!(mul, "fmul {x:d}, {x:d}, {b:d}");
    binary!(div, "fdiv {x:d}, {x:d}, {b:d}");

    pub fn sqrt(a: f64, r: Round) -> (f64, Hw) {
        let mut x = a;
        let h = with_mode!(r, "fsqrt {x:d}, {x:d}", x = inout(vreg) x,);
        (x, h)
    }

    /// 정수로 반올림. FRINTI는 FPCR 모드를 쓰고 부정확 예외를 내지 않는다
    pub fn round_int(a: f64, r: Round) -> (f64, Hw) {
        let mut x = a;
        let h = with_mode!(r, "frinti {x:d}, {x:d}", x = inout(vreg) x,);
        (x, h)
    }

    pub fn i64_to_f64(i: i64, r: Round) -> (f64, Hw) {
        let x: f64;
        let h = with_mode!(r, "scvtf {x:d}, {i}", x = out(vreg) x, i = in(reg) i,);
        (x, h)
    }

    pub fn i64_to_f32(i: i64, r: Round) -> (f32, Hw) {
        let x: f32;
        let h = with_mode!(r, "scvtf {x:s}, {i}", x = out(vreg) x, i = in(reg) i,);
        (x, h)
    }

    pub fn f64_to_f32(a: f64, r: Round) -> (f32, Hw) {
        let x: f32;
        let h = with_mode!(r, "fcvt {x:s}, {a:d}", x = out(vreg) x, a = in(vreg) a,);
        (x, h)
    }
}

pub use arch::{add, div, f64_to_f32, i64_to_f32, i64_to_f64, mul, round_int, sqrt};
