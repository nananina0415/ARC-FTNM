//! 진단 기록. 환경 변수 NNIX_TRACE가 있으면 입력 변화와 실행 요청을 표준 오류에 남긴다.
//! 줄 머리는 [단조 시각(ms) pid 실행 파일]이라 exec로 이어지는 프로세스 사이의 순서를 볼 수 있다.

use std::ffi::{CStr, c_char};
use std::sync::OnceLock;

pub fn on() -> bool {
    static ON: OnceLock<bool> = OnceLock::new();
    *ON.get_or_init(|| std::env::var_os("NNIX_TRACE").is_some())
}

pub fn log(message: std::fmt::Arguments) {
    let mut t = libc::timespec { tv_sec: 0, tv_nsec: 0 };
    unsafe { libc::clock_gettime(libc::CLOCK_MONOTONIC, &mut t) };
    let ms = t.tv_sec as i64 * 1000 + t.tv_nsec as i64 / 1_000_000;
    let exe = std::env::args().next().unwrap_or_default();
    eprintln!("[{ms} {} {exe}] {message}", std::process::id());
}

/// C 부분(proc.c)의 기록
#[unsafe(no_mangle)]
pub extern "C" fn nnix_pi_trace(message: *const c_char) {
    if on() && !message.is_null() {
        log(format_args!("{}", unsafe { CStr::from_ptr(message) }.to_string_lossy()));
    }
}
