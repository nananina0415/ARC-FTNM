//! 명령 하나를 MMIXAL 형식 문자열로 바꾼다(실행 추적용)

use super::opcode::*;
use super::special::NAMES;

/// `loc`에 있는 명령 `inst`의 어셈블리 표기. 상대 주소는 절대 주소(#...)로 쓴다
pub fn disasm(loc: u64, inst: u32) -> String {
    let op = (inst >> 24) as u8;
    let (x, y, z) = ((inst >> 16) & 0xff, (inst >> 8) & 0xff, inst & 0xff);
    let yz = inst & 0xffff;
    let info = &INFO[op as usize];
    let name = info.name;
    let f = info.flags;
    let special = |r: u32| NAMES.get(r as usize).copied().map(str::to_string).unwrap_or_else(|| r.to_string());
    let operands = if f & REL_ADDR != 0 {
        let (field, width) = if op & 0xfe == JMP { (inst & 0xff_ffff, 24) } else { (yz, 16) };
        let off = if op & 1 != 0 { field as i64 - (1 << width) } else { field as i64 };
        let target = loc.wrapping_add((off << 2) as u64);
        if op & 0xfe == JMP { format!("#{target:x}") } else { format!("${x},#{target:x}") }
    } else {
        match op {
            SETH..=ANDNL => format!("${x},#{yz:x}"),
            GET => format!("${x},{}", special(z)),
            PUT => format!("{},${z}", special(x)),
            PUTI => format!("{},{z}", special(x)),
            POP => format!("{x},{yz}"),
            SAVE => format!("${x},{z}"),
            UNSAVE => format!("{x},${z}"),
            TRAP | TRIP | RESUME | SYNC | SWYM => format!("{x},{y},{z}"),
            // FLOT·FIX 계열: Y는 반올림 모드
            FIX | FIXU | FSQRT | FINT | FLOT..=SFLOTUI => {
                let zs = if f & Z_IMMED != 0 { format!("{z}") } else { format!("${z}") };
                if y == 0 { format!("${x},{zs}") } else { format!("${x},{y},{zs}") }
            }
            NEG | NEGI | NEGU | NEGUI => {
                let zs = if f & Z_IMMED != 0 { format!("{z}") } else { format!("${z}") };
                format!("${x},{y},{zs}")
            }
            _ => {
                let xs = if f & (X_DEST | X_SOURCE) != 0 || op >= 0x80 { format!("${x}") } else { format!("{x}") };
                let ys = if f & Y_IMMED != 0 { format!("{y}") } else { format!("${y}") };
                let zs = if f & Z_IMMED != 0 { format!("{z}") } else { format!("${z}") };
                format!("{xs},{ys},{zs}")
            }
        }
    };
    format!("{name} {operands}")
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn formats() {
        assert_eq!(disasm(0x100, 0x2001_0203), "ADD $1,$2,$3");
        assert_eq!(disasm(0x100, 0x2101_0203), "ADDI $1,$2,3");
        assert_eq!(disasm(0x100, 0x4203_0002), "BZ $3,#108");
        assert_eq!(disasm(0x100, 0xf1ff_ffff), "JMPB #fc");
        assert_eq!(disasm(0, 0xe301_1234), "SETL $1,#1234");
        assert_eq!(disasm(0, 0xfe05_0004), "GET $5,rJ");
    }
}
