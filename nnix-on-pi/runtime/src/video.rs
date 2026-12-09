//! 화면. 640×480 프레임을 DRM/KMS 덤 버퍼에 낸다(mmix-vm/src/host/kiosk.rs와 같은 방식: 연결된 첫 커넥터의 640×480 모드,
//! 없으면 첫 모드에 정수 배율로 가운데). 장치는 NNIX_DRM(기본 /dev/dri/card0).
//! 앱 스레드는 프레임을 넘기기만 하고 화면 스레드가 덤 버퍼로 옮긴다. 화면을 열지 못하면(모니터가 꺼짐 등) 2초 뒤 다시 연다.
//! 8비트 화면(sys_video_indexed_*): 원본 창(320×200, 줄 간격 320) + 팔레트를 FPGA 프레임 변환기와 같은 규칙으로 640×480의 레터박스(nnix_pi_video_letterbox) 안에 늘이고
//! (mmix-fpga/pseudo/frame/frame.pseudo, mmix-vm/src/machine/frame.rs), 글자 마스크가 1인 화소는 출력 버퍼(앱이 글자를 그린 RGB)를 쓴다.

use drm::buffer::DrmFourcc;
use drm::control::{Device as ControlDevice, connector};
use std::alloc::{Layout, alloc_zeroed};
use std::os::fd::{AsFd, BorrowedFd};
use std::sync::{Condvar, Mutex, OnceLock};
use std::thread::JoinHandle;
use std::time::{Duration, Instant};

pub const WIDTH: usize = 640;
pub const HEIGHT: usize = 480;
const SOURCE_BYTES: usize = 1 << 16;
const SOURCE_WIDTH: u64 = 320;
const SOURCE_HEIGHT: u64 = 200;
const MASK_STRIDE: usize = 128;
const MASK_ROWS: usize = 512;
const RGB_BYTES: usize = WIDTH * HEIGHT * 3;
/// 출력 버퍼 정렬(kernel/device/hdmi.h HDMI_FRAME_ALIGN)
const ALIGN: usize = 32;

struct Frame {
    pixels: Vec<u32>,
    serial: u64,
    quit: bool,
}

struct Display {
    frame: Mutex<Frame>,
    changed: Condvar,
    thread: Mutex<Option<JoinHandle<()>>>,
    /// 마지막으로 화면 스레드를 띄운 때
    started: Mutex<Option<Instant>>,
}

static DISPLAY: OnceLock<Display> = OnceLock::new();
/// 화면을 열지 못한 것을 이미 알렸는지(다시 열 때까지 한 번만 알린다)
static REPORTED: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);
/// 이 프로세스의 프레임을 화면(덤 버퍼)에 한 번이라도 냈는지
static SHOWN: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);

/// 첫 프레임이 화면에 나갔는지(input.rs가 그 전의 입력을 넘기지 않는다)
pub fn shown() -> bool {
    SHOWN.load(std::sync::atomic::Ordering::Acquire)
}

/// 런타임 화면을 거치지 않고 직접 그리는 앱(SDL KMSDRM 등)이 첫 프레임을 냈음을 알린다
pub fn mark_shown() {
    if !SHOWN.swap(true, std::sync::atomic::Ordering::AcqRel) && crate::trace::on() {
        crate::trace::log(format_args!("첫 화면(앱이 직접 표시)"));
    }
}

fn display() -> &'static Display {
    DISPLAY.get_or_init(|| {
        Display {
            frame: Mutex::new(Frame { pixels: vec![0; WIDTH * HEIGHT], serial: 0, quit: false }),
            changed: Condvar::new(),
            thread: Mutex::new(None),
            started: Mutex::new(None),
        }
    })
}

fn start() -> &'static Display {
    let d = display();
    let mut t = d.thread.lock().unwrap();
    let mut started = d.started.lock().unwrap();
    // 열지 못하고 끝난 화면 스레드는 2초 뒤 다시 띄운다
    let retry = t.as_ref().is_some_and(|h| h.is_finished())
        && started.is_some_and(|s| s.elapsed() >= Duration::from_secs(2))
        && !d.frame.lock().unwrap().quit;
    if t.is_none() || retry {
        if let Some(h) = t.take() {
            let _ = h.join();
        }
        *started = Some(Instant::now());
        *t = Some(std::thread::spawn(|| {
            if let Err(e) = run(display()) {
                if !REPORTED.swap(true, std::sync::atomic::Ordering::Relaxed) {
                    eprintln!("nnix-pi: 화면을 열지 못했다: {e}");
                }
            }
        }));
    }
    d
}

/// 새 프레임(0x00RRGGBB)을 화면 스레드에 넘긴다
fn submit(fill: impl FnOnce(&mut [u32])) {
    let d = start();
    {
        let mut f = d.frame.lock().unwrap();
        fill(&mut f.pixels);
        f.serial += 1;
    }
    d.changed.notify_one();
}

/// RGB888 640×480
pub fn present_rgb(rgb: &[u8]) {
    submit(|out| {
        for (p, c) in out.iter_mut().zip(rgb.chunks_exact(3)) {
            *p = (c[0] as u32) << 16 | (c[1] as u32) << 8 | c[2] as u32;
        }
    });
}

/// 다른 실행 파일로 바뀌기 전에 화면 스레드를 끝내 장치를 놓는다
pub fn shutdown() {
    let Some(d) = DISPLAY.get() else { return };
    d.frame.lock().unwrap().quit = true;
    d.changed.notify_all();
    if let Some(t) = d.thread.lock().unwrap().take() {
        let _ = t.join();
    }
}

// ── 8비트 화면 ────────────────────────────────────────────────────

struct Indexed {
    screen: *mut u8,
    mask: *mut u8,
    target: *mut u8,
}

// 앱이 쓰는 고정 버퍼의 주소일 뿐이다
unsafe impl Send for Indexed {}
unsafe impl Sync for Indexed {}

static INDEXED: OnceLock<Indexed> = OnceLock::new();

/// 8비트 화면 변환의 그림 범위 (왼쪽, 오른쪽, 위, 아래). 오른쪽·아래는 멈출 위치. 앱이 nnix_pi_video_letterbox로 정한다
static LETTERBOX: Mutex<(u64, u64, u64, u64)> = Mutex::new((0, WIDTH as u64, 0, HEIGHT as u64));

/// 가장자리 화소 수(왼쪽, 위, 오른쪽, 아래)로 그림 범위를 정한다. 범위가 비면 화면 전체를 쓴다
pub fn set_letterbox(left: u32, top: u32, right: u32, bottom: u32) {
    let (l, t, r, b) = (left as u64, top as u64, right as u64, bottom as u64);
    let (w, h) = (WIDTH as u64, HEIGHT as u64);
    *LETTERBOX.lock().unwrap() = if l + r < w && t + b < h { (l, w - r, t, h - b) } else { (0, w, 0, h) };
}

fn buffer(size: usize) -> *mut u8 {
    // 프로그램이 끝날 때까지 쓰는 버퍼라 놓지 않는다
    unsafe { alloc_zeroed(Layout::from_size_align(size, ALIGN).unwrap()) }
}

fn indexed() -> &'static Indexed {
    INDEXED.get_or_init(|| Indexed {
        screen: buffer(SOURCE_BYTES),
        mask: buffer(MASK_STRIDE * MASK_ROWS),
        target: buffer(RGB_BYTES),
    })
}

/// (원본 창, 글자 마스크 창)
pub fn indexed_open() -> (*mut u8, *mut u8) {
    let i = indexed();
    (i.screen, i.mask)
}

/// 글자를 그릴 출력 버퍼(RGB888 640×480)
pub fn indexed_target() -> *mut u8 {
    indexed().target
}

/// 팔레트(256 × RGB)로 원본 창을 늘이고 마스크 자리에는 출력 버퍼 화소를 쓴다. 읽은 마스크는 지운다
pub fn indexed_present(palette: &[u8]) {
    let i = indexed();
    let (screen, mask, target) = unsafe {
        (
            std::slice::from_raw_parts(i.screen, SOURCE_BYTES),
            std::slice::from_raw_parts_mut(i.mask, MASK_STRIDE * MASK_ROWS),
            std::slice::from_raw_parts(i.target, RGB_BYTES),
        )
    };
    let pal: Vec<u32> =
        palette.chunks_exact(3).map(|c| (c[0] as u32) << 16 | (c[1] as u32) << 8 | c[2] as u32).collect();
    let (left, right, top, bottom) = *LETTERBOX.lock().unwrap();
    submit(|out| {
        // 그림 범위(LETTERBOX) 안에 가로 2배, 세로는 acc += 200, acc ≥ 범위 높이면 다음 원본 줄
        let height = bottom - top;
        let (mut acc, mut base) = (0u64, 0u64);
        for (y, row) in out.chunks_exact_mut(WIDTH).enumerate() {
            let y = y as u64;
            let in_row = top <= y && y < bottom;
            let m = &mask[y as usize * MASK_STRIDE..y as usize * MASK_STRIDE + WIDTH / 8];
            for (x, px) in row.iter_mut().enumerate() {
                if m[x / 8] >> (x % 8) & 1 != 0 {
                    let o = (y as usize * WIDTH + x) * 3;
                    *px = (target[o] as u32) << 16 | (target[o + 1] as u32) << 8 | target[o + 2] as u32;
                    continue;
                }
                let x = x as u64;
                *px = if in_row && left <= x && x < right && base < SOURCE_HEIGHT {
                    pal[screen[(base * SOURCE_WIDTH + (x - left) / 2) as usize] as usize]
                } else {
                    0
                };
            }
            if in_row {
                acc += SOURCE_HEIGHT;
                if acc >= height {
                    acc -= height;
                    base += 1;
                }
            }
        }
    });
    mask[..MASK_STRIDE * HEIGHT].fill(0);
}

// ── 화면 스레드 ───────────────────────────────────────────────────

struct Card(std::fs::File);

impl AsFd for Card {
    fn as_fd(&self) -> BorrowedFd<'_> {
        self.0.as_fd()
    }
}

impl drm::Device for Card {}
impl ControlDevice for Card {}

fn run(d: &Display) -> Result<(), String> {
    let path = std::env::var("NNIX_DRM").unwrap_or_else(|_| "/dev/dri/card0".to_string());
    let file = std::fs::OpenOptions::new().read(true).write(true).open(&path).map_err(|e| format!("{path}: {e}"))?;
    let card = Card(file);
    let res = card.resource_handles().map_err(|e| format!("DRM 자원: {e}"))?;
    let conn = res
        .connectors()
        .iter()
        .filter_map(|&h| card.get_connector(h, true).ok())
        .find(|c| c.state() == connector::State::Connected && !c.modes().is_empty())
        .ok_or("연결된 화면이 없다")?;
    let mode = *conn.modes().iter().find(|m| m.size() == (WIDTH as u16, HEIGHT as u16)).unwrap_or(&conn.modes()[0]);
    let encoder = conn.current_encoder().or_else(|| conn.encoders().first().copied()).ok_or("인코더가 없다")?;
    let crtc = card
        .get_encoder(encoder)
        .ok()
        .and_then(|e| e.crtc())
        .or_else(|| res.crtcs().first().copied())
        .ok_or("CRTC가 없다")?;
    let (w, h) = (mode.size().0 as usize, mode.size().1 as usize);
    let mut db =
        card.create_dumb_buffer((w as u32, h as u32), DrmFourcc::Xrgb8888, 32).map_err(|e| format!("덤 버퍼: {e}"))?;
    let fb = card.add_framebuffer(&db, 24, 32).map_err(|e| format!("프레임버퍼: {e}"))?;
    card.set_crtc(crtc, Some(fb), (0, 0), &[conn.handle()], Some(mode)).map_err(|e| format!("모드 설정: {e}"))?;
    let pitch = drm::buffer::Buffer::pitch(&db) as usize;
    let mut map = card.map_dumb_buffer(&mut db).map_err(|e| format!("덤 버퍼 매핑: {e}"))?;
    map.fill(0);
    REPORTED.store(false, std::sync::atomic::Ordering::Relaxed);

    // 정수 배율과 가운데 위치
    let scale = (w / WIDTH).min(h / HEIGHT).max(1);
    let (ox, oy) = (w.saturating_sub(WIDTH * scale) / 2, h.saturating_sub(HEIGHT * scale) / 2);
    let mut local = vec![0u32; WIDTH * HEIGHT];
    let mut serial = 0;
    loop {
        {
            let mut f = d.frame.lock().unwrap();
            while f.serial == serial && !f.quit {
                f = d.changed.wait(f).unwrap();
            }
            if f.quit {
                return Ok(());
            }
            serial = f.serial;
            local.copy_from_slice(&f.pixels);
        }
        for y in 0..HEIGHT {
            for sy in 0..scale {
                let row = (oy + y * scale + sy) * pitch;
                if row + (ox + WIDTH * scale) * 4 > map.len() {
                    continue;
                }
                for x in 0..WIDTH {
                    let px = local[y * WIDTH + x].to_le_bytes();
                    for sx in 0..scale {
                        let o = row + (ox + x * scale + sx) * 4;
                        map[o..o + 4].copy_from_slice(&px);
                    }
                }
            }
        }
        if !SHOWN.swap(true, std::sync::atomic::Ordering::AcqRel) && crate::trace::on() {
            crate::trace::log(format_args!("첫 화면"));
        }
    }
}
