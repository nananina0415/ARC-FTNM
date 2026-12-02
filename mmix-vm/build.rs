// 흉내 낼 보드를 골라 그 보드의 상수 파일(src/board.rs가 포함)을 만든다.
// 보드는 drivers/<이름>/board.ld가 있는 폴더이고, VIRTUAL_BOARD가 0이 아닌 폴더(drivers/vm 등)는 제외한다.
// 환경 변수 MMIX_BOARD로 고르며, 비워 두면 실제 보드가 하나일 때 그것을 쓴다.
use std::{env, fs, path::Path};

fn main() {
    let drivers = Path::new(env!("CARGO_MANIFEST_DIR")).join("../drivers");
    println!("cargo:rerun-if-env-changed=MMIX_BOARD");
    println!("cargo:rerun-if-changed={}", drivers.display());

    let mut boards = Vec::new();
    for entry in fs::read_dir(&drivers).unwrap_or_else(|e| panic!("{} 읽기 실패: {e}", drivers.display())) {
        let dir = entry.unwrap().path();
        let ld = dir.join("board.ld");
        let Ok(text) = fs::read_to_string(&ld) else { continue };
        println!("cargo:rerun-if-changed={}", ld.display());
        if symbol(&text, "VIRTUAL_BOARD").unwrap_or(0) != 0 {
            continue;
        }
        boards.push((dir.file_name().unwrap().to_string_lossy().into_owned(), text));
    }
    boards.sort();
    let names: Vec<&str> = boards.iter().map(|(n, _)| n.as_str()).collect();

    let (name, text) = match env::var("MMIX_BOARD") {
        Ok(want) if !want.is_empty() => boards
            .iter()
            .find(|(n, _)| *n == want)
            .unwrap_or_else(|| panic!("MMIX_BOARD={want}인 실제 보드가 없다. 고를 수 있는 보드: {names:?}")),
        _ if boards.len() == 1 => &boards[0],
        _ => panic!("MMIX_BOARD로 흉내 낼 보드를 고른다. 고를 수 있는 보드: {names:?}"),
    };
    let mem_size = symbol(text, "MEM_SIZE").unwrap_or_else(|| panic!("drivers/{name}/board.ld에 MEM_SIZE가 없다"));
    // 장치 맵은 보드마다 코드로 둔다(src/machine/map.rs). cfg로 골라 컴파일한다
    let all: Vec<String> = names.iter().map(|n| format!("\"{n}\"")).collect();
    println!("cargo::rustc-check-cfg=cfg(mmix_board, values({}))", all.join(", "));
    println!("cargo::rustc-cfg=mmix_board=\"{name}\"");
    let out = Path::new(&env::var("OUT_DIR").unwrap()).join("board.rs");
    fs::write(
        out,
        format!(
            "/// 흉내 내는 보드(drivers/{name})\npub const NAME: &str = {name:?};\n\
             /// 게스트 RAM 크기(바이트). drivers/{name}/board.ld의 MEM_SIZE\npub const MEM_SIZE: u64 = {mem_size:#x};\n"
        ),
    )
    .unwrap();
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
