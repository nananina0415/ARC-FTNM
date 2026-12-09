//! nnix-on-pi 런타임: 앱과 메뉴가 쓰는 nnix 커널 API(nnix-os/kernel/sys.h)와 드라이버 함수를 파이(Linux)에서 제공한다.
//! 이름·인자·반환값은 nnix 커널과 같다. C로 둔 부분(c/: FatFs 호환층, 실행 흐름)과 커널 midi.c를 함께 묶는다.
//!   파일: files.rs, 화면: video.rs(DRM/KMS), 입력: input.rs(evdev), 소리: audio.rs(ALSA, OPL3는 Opal)

mod audio;
mod files;
mod input;
mod trace;
mod video;

use std::ffi::{c_char, c_int, c_long, c_uint, c_ulong, c_void};

// ── 시간 ──────────────────────────────────────────────────────────

/// 부팅 이후 경과 시간(초, 마이크로초)
#[unsafe(no_mangle)]
pub extern "C" fn sys_gettime(sec: *mut c_int, usec: *mut c_int) -> c_long {
    let mut ts = libc::timespec { tv_sec: 0, tv_nsec: 0 };
    unsafe { libc::clock_gettime(libc::CLOCK_MONOTONIC, &mut ts) };
    unsafe {
        if !sec.is_null() {
            *sec = ts.tv_sec as c_int;
        }
        if !usec.is_null() {
            *usec = (ts.tv_nsec / 1000) as c_int;
        }
    }
    0
}

#[unsafe(no_mangle)]
pub extern "C" fn timer_get(sec: *mut c_int, usec: *mut c_int) {
    sys_gettime(sec, usec);
}

#[unsafe(no_mangle)]
pub extern "C" fn timer_init() {}

// ── 파일 ──────────────────────────────────────────────────────────

#[unsafe(no_mangle)]
pub extern "C" fn sys_fopen(mode: c_int, path: *const c_char) -> c_long {
    files::open(mode, path)
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_fclose(handle: c_int) -> c_long {
    files::close(handle)
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_fread(handle: c_int, buf: *mut c_void, total: c_long) -> c_long {
    files::read(handle, buf, total)
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_fwrite(handle: c_int, buf: *const c_void, total: c_long) -> c_long {
    files::write(handle, buf, total)
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_fseek(handle: c_int, offset: c_long, whence: c_int) -> c_long {
    files::seek(handle, offset, whence)
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_ftell(handle: c_int) -> c_long {
    files::tell(handle)
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_file_replace_async(path: *const c_char, buffer: *const c_void, size: c_long) -> c_long {
    files::replace_start(path, buffer, size)
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_file_job_poll(job: c_long) -> c_long {
    files::job_poll(job)
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_file_job_wait(job: c_long) -> c_long {
    files::job_wait(job)
}

// ── 화면 ──────────────────────────────────────────────────────────

#[unsafe(no_mangle)]
pub extern "C" fn kernel_init_video() {}

#[unsafe(no_mangle)]
pub extern "C" fn hdmi_init() {}

/// 제출한 프레임을 바로 화면 스레드에 넘기므로 기다릴 일이 없다
#[unsafe(no_mangle)]
pub extern "C" fn hdmi_frame_pending() -> bool {
    false
}

/// RGB888 width×height(640×480만) 프레임을 화면에 낸다. 성공 0, 미지원 -1
#[unsafe(no_mangle)]
pub extern "C" fn hdmi_present(buf: *const u8, width: c_int, height: c_int) -> c_int {
    if buf.is_null() || width != video::WIDTH as c_int || height != video::HEIGHT as c_int {
        return -1;
    }
    let rgb = unsafe { std::slice::from_raw_parts(buf, video::WIDTH * video::HEIGHT * 3) };
    // 화면이 아직 열리지 않았어도(모니터 꺼짐) FPGA처럼 성공이다. 화면 스레드가 다시 연다
    video::present_rgb(rgb);
    0
}

/// 런타임 화면 대신 DRM으로 직접 그리는 앱이 화면을 낸 뒤 부른다. 이때부터 입력을 앱에 넘긴다
#[unsafe(no_mangle)]
pub extern "C" fn nnix_pi_frame_shown() {
    video::mark_shown();
}

/// dev: 0=기본, 1=HDMI, 2=LCD(파이에는 없다)
#[unsafe(no_mangle)]
pub extern "C" fn sys_video_present(dev: c_int, buf: *const c_void) -> c_long {
    match dev {
        0 | 1 => hdmi_present(buf as *const u8, video::WIDTH as c_int, video::HEIGHT as c_int) as c_long,
        _ => -1,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_video_indexed_open(screen: *mut *mut c_void, mask: *mut *mut c_void) -> c_long {
    let (s, m) = video::indexed_open();
    unsafe {
        *screen = s as *mut c_void;
        *mask = m as *mut c_void;
    }
    0
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_video_indexed_target(rgb: *mut *mut c_void) -> c_long {
    unsafe { *rgb = video::indexed_target() as *mut c_void };
    0
}

/// 8비트 화면 변환이 검게 둘 가장자리(include/nnix_pi_video.h). 왼쪽·위는 시작 위치, 오른쪽·아래는 멈출 위치
#[unsafe(no_mangle)]
pub extern "C" fn nnix_pi_video_letterbox(left: c_uint, top: c_uint, right: c_uint, bottom: c_uint) {
    video::set_letterbox(left, top, right, bottom);
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_video_indexed_present(palette: *const c_void) -> c_long {
    let p = unsafe { std::slice::from_raw_parts(palette as *const u8, 256 * 3) };
    video::indexed_present(p);
    0
}

/// 렌더 가속기는 아직 없다(앱은 소프트웨어로 그린다)
#[unsafe(no_mangle)]
pub extern "C" fn sys_render_open(regs: *mut *mut c_void) -> c_long {
    let _ = regs;
    -1
}

// ── 입력 ──────────────────────────────────────────────────────────

/// nnix-os/kernel/device/usb.h joystick_t
#[repr(C)]
pub struct Joystick {
    axis_x: c_int,
    axis_y: c_int,
    buttons: u32,
}

#[unsafe(no_mangle)]
pub extern "C" fn usb_init() {}

#[unsafe(no_mangle)]
pub extern "C" fn usb_joystick(out: *mut Joystick) -> c_int {
    if out.is_null() {
        return -1;
    }
    let (x, y, buttons) = input::joystick();
    unsafe { *out = Joystick { axis_x: x, axis_y: y, buttons } };
    0
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_input_joystick(dev: c_int, out: *mut Joystick) -> c_long {
    match dev {
        0 | 1 => usb_joystick(out) as c_long,
        _ => -1,
    }
}

// ── 소리 ──────────────────────────────────────────────────────────

/// 완료음·동작 중 비프. 파이에서는 소리를 내지 않는다
#[unsafe(no_mangle)]
pub extern "C" fn sys_beep(count: c_int, heartbeat: c_int) {
    let _ = (count, heartbeat);
}

/// 효과음 버퍼(11025 Hz, 16비트 스테레오, len 바이트)를 재생한다
#[unsafe(no_mangle)]
pub extern "C" fn sys_audio_write(buf: *const i16, len: c_long) -> c_long {
    audio_write(buf, len as c_int) as c_long
}

#[unsafe(no_mangle)]
pub extern "C" fn audio_init() {}

#[unsafe(no_mangle)]
pub extern "C" fn audio_write(buf: *const i16, len: c_int) -> c_int {
    if buf.is_null() || len <= 0 {
        return 0;
    }
    let samples = unsafe { std::slice::from_raw_parts(buf, len as usize / 2) };
    audio::sfx(samples);
    0
}

#[unsafe(no_mangle)]
pub extern "C" fn opl_init() {}

/// OPL3 레지스터 하나(9비트 주소). midi.c도 이 함수를 부른다
#[unsafe(no_mangle)]
pub extern "C" fn opl_write(reg: c_uint, data: c_uint) -> c_int {
    audio::opl(reg as u16, data as u8);
    0
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_opl_write(reg: c_uint, data: c_uint) -> c_long {
    opl_write(reg, data) as c_long
}

unsafe extern "C" {
    fn midi_set_patches(genmidi: *const c_void, len: c_long) -> c_int;
    fn midi_write(msg: c_ulong) -> c_int;
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_midi_patches(genmidi: *const c_void, len: c_long) -> c_long {
    unsafe { midi_set_patches(genmidi, len) as c_long }
}

#[unsafe(no_mangle)]
pub extern "C" fn sys_midi_write(msg: c_ulong) -> c_long {
    unsafe { midi_write(msg) as c_long }
}

// ── 실행 흐름 ─────────────────────────────────────────────────────

/// 다른 실행 파일로 바뀌기 전에(c/proc.c) 소리·화면 장치를 놓는다
#[unsafe(no_mangle)]
pub extern "C" fn nnix_pi_shutdown() {
    audio::shutdown();
    video::shutdown();
}
