// 흉내 내는 보드의 상수. build.rs가 MMIX_BOARD로 고른 drivers/<보드>/board.ld에서 만든다.
include!(concat!(env!("OUT_DIR"), "/board.rs"));
