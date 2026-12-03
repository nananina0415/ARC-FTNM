//! MMIO 주소 디코더. 보드마다 FPGA의 MmioDecoder와 같은 블록 배치를 둔다.

#[cfg(not(mmix_board = "PA100T-EDU"))]
compile_error!("이 보드의 장치 맵이 없다(src/machine/map.rs)");

/// Target 순서대로의 이름(측정 출력용)
pub const TARGET_NAMES: [&str; 11] = ["ROM", "콘솔", "SD", "HDMI", "타이머", "USB", "프레임", "렌더", "시스템", "믹서", "OPL"];

/// MMIO 장치
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Target {
    Rom,
    Console,
    Sd,
    Hdmi,
    Timer,
    Usb,
    Frame,
    Render,
    Sys,
    Mixer,
    Opl,
}

/// MMIO 오프셋(2^48 기준)을 (장치, 장치 첫 블록 기준 오프셋)으로 나눈다. 없는 주소면 `None`.
/// PA100T-EDU: mmix-fpga/pseudo/system/mmio_decoder.pseudo, drivers/PA100T-EDU/memmap.c, drivers/fpga/memmap.c
#[cfg(mmix_board = "PA100T-EDU")]
pub fn decode(offset: u64) -> Option<(Target, u64)> {
    if offset >> 28 != 0 {
        return None;
    }
    let block = offset >> 12;
    let within = |first: u64| offset - (first << 12);
    Some(match block {
        0..=15 => (Target::Rom, offset),
        16 => (Target::Console, within(16)),
        17 => (Target::Sd, within(17)),
        24..=27 => (Target::Hdmi, within(24)),
        34 => (Target::Timer, within(34)),
        35 => (Target::Usb, within(35)),
        0xff80..=0xffbf => (Target::Frame, within(0xff80)),
        0xfffc => (Target::Render, within(0xfffc)),
        0xfffd => (Target::Sys, within(0xfffd)),
        0xfffe => (Target::Mixer, within(0xfffe)),
        0xffff => (Target::Opl, within(0xffff)),
        _ => return None,
    })
}

/// 부분 쓰기(옥타가 아닌 store)를 받는 장치
pub fn accepts_partial(target: Target) -> bool {
    target == Target::Frame
}
