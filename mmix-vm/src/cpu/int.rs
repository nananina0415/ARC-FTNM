//! 정수·바이트 단위 연산. 경계 동작은 MMIXware `mmix-arith.w`와 같다.

const SIGN: u64 = 1 << 63;

/// 부호 있는 곱. (곱의 하위 64비트, 오버플로)
pub fn mul_signed(y: u64, z: u64) -> (u64, bool) {
    let p = (y as i64 as i128) * (z as i64 as i128);
    (p as u64, p != p as i64 as i128)
}

/// 부호 없는 곱. (하위 64비트, 상위 64비트 = rH)
pub fn mul_unsigned(y: u64, z: u64) -> (u64, u64) {
    let p = (y as u128) * (z as u128);
    (p as u64, (p >> 64) as u64)
}

/// 부호 있는 나눗셈(z ≠ 0). 몫은 내림, 나머지는 z와 부호가 같다. (몫, 나머지, 오버플로)
/// -2^63 / -1은 몫이 넘쳐 -2^63, 나머지 0, 오버플로다.
pub fn div_signed(y: u64, z: u64) -> (u64, u64, bool) {
    let (y, z) = (y as i64 as i128, z as i64 as i128);
    let q = y.div_euclid(z);
    // div_euclid는 나머지를 0 이상으로 만든다. MMIX는 내림 몫이라 z < 0이고 나머지가 있으면 몫을 하나 줄인다
    let (q, r) = if z < 0 && y - q * z != 0 { (q - 1, y - (q - 1) * z) } else { (q, y - q * z) };
    (q as u64, r as u64, q != q as i64 as i128)
}

/// 부호 없는 나눗셈 (hi:y) / z. hi ≥ z(z = 0 포함)이면 몫은 hi, 나머지는 y다. (몫, 나머지)
pub fn div_unsigned(hi: u64, y: u64, z: u64) -> (u64, u64) {
    if hi >= z {
        return (hi, y);
    }
    // 상위가 0이면(rD = 0, 흔한 경우) 64비트 나눗셈으로 된다. 위 조건에서 z ≠ 0이다
    if hi == 0 {
        return (y / z, y % z);
    }
    let n = ((hi as u128) << 64) | y as u128;
    ((n / z as u128) as u64, (n % z as u128) as u64)
}

/// SL: 왼쪽으로 밀고, 다시 산술 시프트로 되돌렸을 때 원래 값이 아니면 오버플로. (결과, 오버플로)
pub fn shift_left_signed(y: u64, s: u64) -> (u64, bool) {
    if s >= 64 {
        return (0, y != 0);
    }
    let x = y << s;
    (x, ((x as i64) >> s) as u64 != y)
}

pub fn shift_left(y: u64, s: u64) -> u64 {
    if s >= 64 { 0 } else { y << s }
}

/// SR(부호 확장)·SRU(0 채움). s ≥ 64면 부호 비트 또는 0만 남는다
pub fn shift_right(y: u64, s: u64, unsigned: bool) -> u64 {
    match (unsigned, s >= 64) {
        (true, true) => 0,
        (true, false) => y >> s,
        (false, true) => ((y as i64) >> 63) as u64,
        (false, false) => ((y as i64) >> s) as u64,
    }
}

/// MOR·MXOR: y와 z를 8×8 비트 행렬로 보는 불 곱(OR 또는 XOR로 합친다)
pub fn bool_mult(y: u64, z: u64, xor: bool) -> u64 {
    let mut x = 0u64;
    for k in 0..8 {
        let byte = (y >> (8 * k)) & 0xff;
        if byte == 0 {
            continue;
        }
        // z의 각 바이트에서 비트 k를 골라 그 바이트 전체로 펼친 마스크
        let a = ((z >> k) & 0x0101_0101_0101_0101) * 0xff;
        let c = byte * 0x0101_0101_0101_0101;
        if xor { x ^= a & c } else { x |= a & c }
    }
    x
}

/// BDIF: 바이트마다 포화 뺄셈 max(y - z, 0)
pub fn byte_diff(y: u64, z: u64) -> u64 {
    let (y, z) = (y.to_be_bytes(), z.to_be_bytes());
    u64::from_be_bytes(std::array::from_fn(|i| y[i].saturating_sub(z[i])))
}

/// WDIF: 와이드(16비트)마다 포화 뺄셈
pub fn wyde_diff(y: u64, z: u64) -> u64 {
    (0..4).fold(0, |x, i| {
        let s = 16 * i;
        x | (((y >> s) as u16).saturating_sub((z >> s) as u16) as u64) << s
    })
}

/// TDIF: 테트라(32비트)마다 포화 뺄셈
pub fn tetra_diff(y: u64, z: u64) -> u64 {
    let hi = ((y >> 32) as u32).saturating_sub((z >> 32) as u32) as u64;
    let lo = (y as u32).saturating_sub(z as u32) as u64;
    (hi << 32) | lo
}

/// ODIF: 부호 없는 64비트 포화 뺄셈
pub fn octa_diff(y: u64, z: u64) -> u64 {
    y.saturating_sub(z)
}

/// 분기·CS·ZS의 조건. opcode 비트 1..3이 음수·0·양수·홀수, 비트 3이 부정이다
pub fn register_truth(o: u64, op: u8) -> bool {
    let b = match (op >> 1) & 3 {
        0 => o & SIGN != 0,
        1 => o == 0,
        2 => o & SIGN == 0 && o != 0,
        _ => o & 1 != 0,
    };
    b ^ (op & 8 != 0)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn signed_division_floors() {
        assert_eq!(div_signed(7, -2i64 as u64), (-4i64 as u64, -1i64 as u64, false));
        assert_eq!(div_signed(-7i64 as u64, 2), (-4i64 as u64, 1, false));
        assert_eq!(div_signed(-7i64 as u64, -2i64 as u64), (3, -1i64 as u64, false));
        assert_eq!(div_signed(i64::MIN as u64, -1i64 as u64), (i64::MIN as u64, 0, true));
    }

    #[test]
    fn byte_ops() {
        assert_eq!(byte_diff(0x0510_ff00_0000_0001, 0x0320_0100_0000_0002), 0x0200_fe00_0000_0000);
        assert_eq!(wyde_diff(0x0005_0001_ffff_0000, 0x0003_0002_0001_0000), 0x0002_0000_fffe_0000);
    }
}
