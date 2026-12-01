// 보드 상수. build.rs가 drivers/vm/board.ld에서 만든다.
include!(concat!(env!("OUT_DIR"), "/board.rs"));
