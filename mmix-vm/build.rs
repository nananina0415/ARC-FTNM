// 보드 상수를 drivers/vm/board.ld에서 읽어 src/board.rs가 포함할 상수 파일을 만든다.
// BIOS ROM(NNIX_BOARD=vm)과 VM이 같은 RAM 크기를 쓰게 하기 위함이다.
use std::{env, fs, path::Path};

fn main() {
    let board = Path::new(env!("CARGO_MANIFEST_DIR")).join("../drivers/vm/board.ld");
    println!("cargo:rerun-if-changed={}", board.display());
    let text = fs::read_to_string(&board).unwrap_or_else(|e| panic!("{} 읽기 실패: {e}", board.display()));
    let mem_size = symbol(&text, "MEM_SIZE").unwrap_or_else(|| panic!("{}에 MEM_SIZE가 없다", board.display()));
    let out = Path::new(&env::var("OUT_DIR").unwrap()).join("board.rs");
    fs::write(out, format!("/// 게스트 RAM 크기(바이트). drivers/vm/board.ld의 MEM_SIZE\npub const MEM_SIZE: u64 = {mem_size:#x};\n")).unwrap();
}

/// `PROVIDE(NAME = 값);` 또는 `NAME = 값;`에서 값(10진수 또는 0x 16진수)을 찾는다
fn symbol(text: &str, name: &str) -> Option<u64> {
    text.lines().find_map(|line| {
        let line = line.trim().trim_start_matches("PROVIDE(");
        let (left, right) = line.split_once('=')?;
        if left.trim() != name {
            return None;
        }
        let value = right.trim().trim_end_matches(';').trim().trim_end_matches(')').trim();
        match value.strip_prefix("0x").or_else(|| value.strip_prefix("0X")) {
            Some(hex) => u64::from_str_radix(hex, 16).ok(),
            None => value.parse().ok(),
        }
    })
}
