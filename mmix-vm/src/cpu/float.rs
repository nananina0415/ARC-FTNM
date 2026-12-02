//! MMIX 부동소수점 명령. 반올림이 필요한 계산은 하드웨어 FPU(fpu.rs)로 하고,
//! MMIX 규칙(MMIXware `mmix-arith.w`)과 하드웨어가 다른 부분은 여기서 맞춘다.
//!   NaN: z가 NaN이면 z를, y만 NaN이면 y를 조용한 NaN으로 돌려주고, 신호 NaN이면 I.
//!   무효 연산의 결과는 #7FF8000000000000에 연산마다 정해진 부호를 붙인 값.
//!   오버플로는 반올림 모드와 관계없이 ±∞이고 O·X.
//!   언더플로(U)는 반올림한 결과가 비정규 수이거나, 0이 아닌 값이 0이 된 경우(정확한 비정규 결과도 포함).
//! 하드웨어 명령이 없는 FREM과 ε 비교(FCMPE·FEQLE·FUNE)는 mmix-arith.w의 정수 알고리즘을 옮겼다.

use super::fpu::{self, Hw};
use super::special::{Round, exc};

const SIGN: u64 = 1 << 63;
const EXP: u64 = 0x7ff0_0000_0000_0000;
const INF: u64 = EXP;
const QUIET: u64 = 1 << 51;
pub const STANDARD_NAN: u64 = 0x7ff8_0000_0000_0000;
/// mmix-arith의 가수 표현에서 숨은 비트 위치(비트 54)
const HIDDEN: u64 = 1 << 54;
const ZERO_EXPONENT: i32 = -1000;

fn is_nan(x: u64) -> bool {
    x & !SIGN > EXP
}

fn is_inf(x: u64) -> bool {
    x & !SIGN == EXP
}

fn is_zero(x: u64) -> bool {
    x & !SIGN == 0
}

fn f(x: u64) -> f64 {
    f64::from_bits(x)
}

/// 두 입력 중 NaN이 있으면 MMIX 규칙의 결과
fn nan_pair(y: u64, z: u64) -> Option<(u64, u32)> {
    let mut e = 0;
    if is_nan(z) {
        if is_nan(y) && y & QUIET == 0 {
            e |= exc::I;
        }
        if z & QUIET == 0 {
            e |= exc::I;
        }
        return Some((z | QUIET, e));
    }
    if is_nan(y) {
        if y & QUIET == 0 {
            e |= exc::I;
        }
        return Some((y | QUIET, e));
    }
    None
}

/// 입력 하나가 NaN이면 조용한 NaN으로
fn nan_one(z: u64) -> Option<(u64, u32)> {
    is_nan(z).then(|| (z | QUIET, if z & QUIET == 0 { exc::I } else { 0 }))
}

/// 하드웨어 결과를 MMIX 규칙으로 맞춘다(오버플로 값, X·O·U)
fn finish(x: f64, h: Hw) -> (u64, u32) {
    let x = x.to_bits();
    let mut e = if h.inexact { exc::X } else { 0 };
    if h.overflow {
        return ((x & SIGN) | INF, e | exc::O | exc::X);
    }
    if x & EXP == 0 && (x & !SIGN != 0 || h.inexact) {
        e |= exc::U;
    }
    (x, e)
}

pub fn fadd(y: u64, z: u64, r: Round) -> (u64, u32) {
    if let Some(v) = nan_pair(y, z) {
        return v;
    }
    if is_inf(y) && is_inf(z) && (y ^ z) & SIGN != 0 {
        return ((z & SIGN) | STANDARD_NAN, exc::I);
    }
    let (x, h) = fpu::add(f(y), f(z), r);
    finish(x, h)
}

/// FSUB = FADD(y, -z). z가 NaN이면 부호를 바꾸지 않는다
pub fn fsub(y: u64, z: u64, r: Round) -> (u64, u32) {
    fadd(y, if is_nan(z) { z } else { z ^ SIGN }, r)
}

pub fn fmul(y: u64, z: u64, r: Round) -> (u64, u32) {
    if let Some(v) = nan_pair(y, z) {
        return v;
    }
    if (is_zero(y) && is_inf(z)) || (is_inf(y) && is_zero(z)) {
        return (((y ^ z) & SIGN) | STANDARD_NAN, exc::I);
    }
    let (x, h) = fpu::mul(f(y), f(z), r);
    finish(x, h)
}

pub fn fdiv(y: u64, z: u64, r: Round) -> (u64, u32) {
    if let Some(v) = nan_pair(y, z) {
        return v;
    }
    let sign = (y ^ z) & SIGN;
    if (is_zero(y) && is_zero(z)) || (is_inf(y) && is_inf(z)) {
        return (sign | STANDARD_NAN, exc::I);
    }
    if is_zero(z) && !is_zero(y) && !is_inf(y) {
        return (sign | INF, exc::Z);
    }
    let (x, h) = fpu::div(f(y), f(z), r);
    finish(x, h)
}

/// FSQRT. 0이 아닌 음수(음의 NaN 포함)는 부호 있는 표준 NaN과 I
pub fn fsqrt(z: u64, r: Round) -> (u64, u32) {
    if z & SIGN != 0 && !is_zero(z) {
        return (SIGN | STANDARD_NAN, exc::I);
    }
    if let Some(v) = nan_one(z) {
        return v;
    }
    let (x, h) = fpu::sqrt(f(z), r);
    finish(x, h)
}

/// FINT. 부정확 예외는 내지 않는다
pub fn fint(z: u64, r: Round) -> (u64, u32) {
    if let Some(v) = nan_one(z) {
        return v;
    }
    if is_inf(z) || is_zero(z) {
        return (z, 0);
    }
    (fpu::round_int(f(z), r).0.to_bits(), 0)
}

/// FIX·FIXU. NaN·∞는 그대로 돌려주고 I. 정수 범위를 넘으면 2^64로 나눈 나머지이고, FIX만 W
pub fn fix(z: u64, r: Round, unsigned: bool) -> (u64, u32) {
    if is_nan(z) || is_inf(z) {
        return (z, exc::I);
    }
    let (v, _) = fint(z, r);
    if is_zero(v) {
        return (0, 0);
    }
    let e = ((v >> 52) & 0x7ff) as i32;
    let m = (v & ((1 << 52) - 1)) | (1 << 52);
    let shift = e - 1075;
    let mag = if shift >= 64 {
        0
    } else if shift >= 0 {
        m << shift
    } else {
        m >> -shift
    };
    let negative = v & SIGN != 0;
    // |v| ≥ 2^63이면 부호 있는 범위를 넘는다. -2^63만 예외
    let overflow = e > 1086 || (e == 1086 && (m != 1 << 52 || !negative));
    let x = if negative { mag.wrapping_neg() } else { mag };
    (x, if overflow && !unsigned { exc::W } else { 0 })
}

/// FLOT·FLOTU·SFLOT·SFLOTU. SFLOT 계열은 단정도로 반올림한 뒤 넓힌다
pub fn flot(z: u64, r: Round, unsigned: bool, short: bool) -> (u64, u32) {
    if z == 0 {
        return (0, 0);
    }
    // 부호 없는 2^63 이상은 반을 변환한 뒤 두 배로(버린 비트는 가장 낮은 비트에 모아 반올림을 보존)
    let halve = unsigned && z & SIGN != 0;
    let i = if halve { ((z >> 1) | (z & 1)) as i64 } else { z as i64 };
    let (x, h) = if short {
        let (s, h) = fpu::i64_to_f32(i, r);
        ((if halve { s * 2.0 } else { s }) as f64, h)
    } else {
        let (d, h) = fpu::i64_to_f64(i, r);
        (if halve { d * 2.0 } else { d }, h)
    };
    (x.to_bits(), if h.inexact { exc::X } else { 0 })
}

/// 비교: -1, 0, 1, 순서 없음(NaN)은 2. ±0은 같다
pub fn fcomp(y: u64, z: u64) -> i32 {
    match f(y).partial_cmp(&f(z)) {
        None => 2,
        Some(core::cmp::Ordering::Less) => -1,
        Some(core::cmp::Ordering::Equal) => 0,
        Some(core::cmp::Ordering::Greater) => 1,
    }
}

/// LDSF: 단정도 값을 넓힌다(정확). NaN은 가수를 그대로 옮기고 조용하게 만들지 않는다
pub fn load_sf(t: u32) -> u64 {
    if (t >> 23) & 0xff == 0xff && t & 0x7f_ffff != 0 {
        return (((t as u64) & 0x8000_0000) << 32) | EXP | (((t & 0x7f_ffff) as u64) << 29);
    }
    (f32::from_bits(t) as f64).to_bits()
}

/// STSF: 단정도로 반올림한다. 오버플로는 ±∞, U는 단정도 결과 기준
pub fn store_sf(x: u64, r: Round) -> (u32, u32) {
    let sign = ((x >> 32) & 0x8000_0000) as u32;
    if is_zero(x) {
        return (sign, 0);
    }
    if is_inf(x) {
        return (sign | 0x7f80_0000, 0);
    }
    if is_nan(x) {
        let e = if x & QUIET == 0 { exc::I } else { 0 };
        return (sign | 0x7f80_0000 | (((x | QUIET) >> 29) & 0x7f_ffff) as u32, e);
    }
    let (s, h) = fpu::f64_to_f32(f(x), r);
    let t = s.to_bits();
    let mut e = if h.inexact { exc::X } else { 0 };
    if h.overflow {
        return ((t & 0x8000_0000) | 0x7f80_0000, e | exc::O | exc::X);
    }
    if t & 0x7f80_0000 == 0 && (t & 0x7fff_ffff != 0 || h.inexact) {
        e |= exc::U;
    }
    (t, e)
}

// ---- mmix-arith.w의 정수 표현: 가수는 숨은 비트를 비트 54에 둔 u64, 지수 e는 (바이어스 지수 - 1) ----

#[derive(Clone, Copy, PartialEq, Eq)]
enum Kind {
    Zero,
    Num,
    Inf,
    Nan,
}

/// funpack: (종류, 가수, 지수, 음수 여부). 비정규 수는 정규화하고 지수를 음수로 둔다
fn unpack(x: u64) -> (Kind, u64, i32, bool) {
    let neg = x & SIGN != 0;
    let mut f = (x << 2) & (HIDDEN - 1);
    let mut ee = ((x >> 52) & 0x7ff) as i32;
    if ee != 0 {
        f |= HIDDEN;
        let kind = if ee < 0x7ff {
            Kind::Num
        } else if f == HIDDEN {
            Kind::Inf
        } else {
            Kind::Nan
        };
        return (kind, f, ee - 1, neg);
    }
    if f == 0 {
        return (Kind::Zero, 0, ZERO_EXPONENT, neg);
    }
    while f & HIDDEN == 0 {
        ee -= 1;
        f <<= 1;
    }
    (Kind::Num, f, ee, neg)
}

/// fpack(ROUND_OFF): FREM의 결과는 정확하므로 0 쪽 반올림만 쓴다. (값, 예외)
fn pack_exact(f: u64, mut e: i32, neg: bool) -> (u64, u32) {
    let mut o;
    if e > 0x7fd {
        e = 0x7ff;
        o = 0;
    } else if e < 0 {
        if e < -54 {
            o = 1;
        } else {
            o = f >> -e;
            if o << -e != f {
                o |= 1;
            }
        }
        e = 0;
    } else {
        o = f;
    }
    let mut x = 0;
    if o & 3 != 0 {
        x |= exc::X;
    }
    o >>= 2;
    o = o.wrapping_add((e as u64) << 52);
    if o >= EXP {
        x |= exc::O | exc::X;
    } else if o < 1 << 52 {
        x |= exc::U;
    }
    (if neg { o | SIGN } else { o }, x)
}

/// FREM: y - n·z (n은 y/z에 가장 가까운 정수, 같으면 짝수). 결과는 정확하다
pub fn frem(y: u64, z: u64) -> (u64, u32) {
    if let Some(v) = nan_pair(y, z) {
        return v;
    }
    let (yt, mut yf, mut ye, ys) = unpack(y);
    let (zt, zf, ze, _) = unpack(z);
    match (yt, zt) {
        (_, Kind::Zero) | (Kind::Inf, _) => return ((y & SIGN) | STANDARD_NAN, exc::I),
        (Kind::Zero, _) | (Kind::Num, Kind::Inf) => return (y, 0),
        _ => {}
    }
    let mut odd = false;
    let mut complement_from_loop = false;
    while ye >= ze {
        if yf == zf {
            return (if ys { SIGN } else { 0 }, 0);
        }
        if yf < zf {
            if ye == ze {
                complement_from_loop = true;
                break;
            }
            ye -= 1;
            yf <<= 1;
        }
        yf -= zf;
        if ye == ze {
            odd = true;
        }
        while yf < HIDDEN {
            ye -= 1;
            yf <<= 1;
        }
    }
    if !complement_from_loop {
        if ye < ze - 1 {
            return pack_exact(yf, ye, ys);
        }
        yf >>= 1;
    }
    // 나머지 yf와 z - yf 중 작은 쪽(같으면 몫이 짝수가 되는 쪽)
    let mut xf = zf - yf;
    let mut xe = ze;
    let mut xs = !ys;
    if xf > yf || (xf == yf && !odd) {
        xf = yf;
        xs = ys;
    }
    while xf < HIDDEN {
        xe -= 1;
        xf <<= 1;
    }
    pack_exact(xf, xe, xs)
}

/// ε 비교(rE). `similar`가 참이면 FCMPE·FUNE의 "ε 근방", 거짓이면 FEQLE의 "ε 안에서 같음".
/// 1이면 성립, 0이면 아님, 2면 순서 없음(NaN 또는 ε가 음수·NaN)
pub fn feps(y: u64, z: u64, eps: u64, similar: bool) -> i32 {
    let (et, mut ef, mut ee, es) = unpack(eps);
    if es {
        return 2;
    }
    match et {
        Kind::Nan => return 2,
        Kind::Inf => ee = 10000,
        _ => {}
    }
    let (yt, mut yf, mut ye, mut ys) = unpack(y);
    let (zt, mut zf, mut ze, mut zs) = unpack(z);
    match (yt, zt) {
        (Kind::Nan, _) | (_, Kind::Nan) => return 2,
        (Kind::Inf, Kind::Inf) => return (ys == zs || ee >= 1023) as i32,
        (Kind::Inf, _) | (_, Kind::Inf) => return (similar && ee >= 1022) as i32,
        (Kind::Zero, Kind::Zero) => return 1,
        (Kind::Zero, Kind::Num) | (Kind::Num, Kind::Zero) if !similar => return 0,
        _ => {}
    }
    // 비정규 수는 정규화하지 않은 가수와 지수 0으로 비교한다
    if ye < 0 && yt != Kind::Zero {
        yf = y << 2;
        ye = 0;
    }
    if ze < 0 && zt != Kind::Zero {
        zf = z << 2;
        ze = 0;
    }
    if ye < ze || (ye == ze && yf < zf) {
        core::mem::swap(&mut yf, &mut zf);
        core::mem::swap(&mut ye, &mut ze);
        core::mem::swap(&mut ys, &mut zs);
    }
    if ze == ZERO_EXPONENT {
        ze = ye;
    }
    let d = ye - ze;
    if !similar {
        ee -= d;
    }
    if ee >= 1023 {
        return 1;
    }
    let (mut o, oo) = if d > 54 {
        (0, zf)
    } else {
        let o = zf >> d;
        (o, o << d)
    };
    if oo != zf {
        if ee < 1020 {
            return 0;
        }
        o += if ys == zs { 0 } else { 1 };
    }
    let o = if ys == zs { yf.wrapping_sub(o) } else { yf.wrapping_add(o) };
    if o == 0 {
        return 1;
    }
    if ee < 968 {
        return 0;
    }
    if ee >= 1021 {
        let s = (ee - 1021) as u32;
        ef = if s >= 64 { 0 } else { ef << s };
    } else {
        let s = (1021 - ee) as u32;
        ef = if s >= 64 { 0 } else { ef >> s };
    }
    (o <= ef) as i32
}
