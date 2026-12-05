//! 파일(sys_fopen 등). "/"로 시작하는 경로는 nnix SD 루트, 나머지는 게임 폴더(현재 디렉터리) 기준이다(runtime/c/ff_posix.c).
//! 핸들 0~2는 표준 입출력이고 1·2에 쓰면 표준 출력·오류로 간다. 반환값 규약은 nnix 커널(kernel/sys.c, fs.c)과 같다.
//! 파일 교체 작업(sys_file_replace_async)은 시작할 때 임시 파일 <경로>.tmp에 쓰고 대상으로 이름을 바꿔 끝낸다.

use std::ffi::{CStr, c_char, c_int, c_long, c_void};
use std::fs::{File, OpenOptions};
use std::io::{Read, Seek, SeekFrom, Write};
use std::sync::Mutex;

/// FatFs 커널과 같은 열린 파일 수(핸들 0~2 포함)
const MAX_FILES: usize = 16;
const FIRST: usize = 3;

static FILES: Mutex<Vec<Option<File>>> = Mutex::new(Vec::new());
/// 파일 교체 작업 결과(1 성공, -1 실패). None은 빈 번호
static JOBS: Mutex<Vec<Option<c_long>>> = Mutex::new(Vec::new());

/// include/fatfs/ff.h NNIX_PI_PATH_MAX
const PATH_MAX: usize = 1024;

unsafe extern "C" {
    /// runtime/c/ff_posix.c: nnix 경로 → 파일 시스템 절대 경로
    fn nnix_pi_path(path: *const c_char, out: *mut c_char) -> *const c_char;
}

/// 파일 시스템 경로("/a"는 SD 루트 기준, 나머지는 게임 폴더 기준)
pub fn path(p: *const c_char) -> Option<String> {
    if p.is_null() {
        return None;
    }
    let mut out = [0 as c_char; PATH_MAX];
    let r = unsafe { nnix_pi_path(p, out.as_mut_ptr()) };
    if r.is_null() {
        return None;
    }
    Some(unsafe { CStr::from_ptr(r) }.to_string_lossy().into_owned())
}

/// mode: 0=r 1=w 2=a 3=r+ 4=w+ 5=a+
pub fn open(mode: c_int, p: *const c_char) -> c_long {
    let Some(p) = path(p) else { return -1 };
    let mut o = OpenOptions::new();
    match mode {
        0 => o.read(true),
        1 => o.write(true).create(true).truncate(true),
        2 => o.append(true).create(true),
        3 => o.read(true).write(true),
        4 => o.read(true).write(true).create(true).truncate(true),
        5 => o.read(true).append(true).create(true),
        _ => return -1,
    };
    let Ok(f) = o.open(&p) else { return -1 };
    let mut files = FILES.lock().unwrap();
    if files.len() < MAX_FILES {
        files.resize_with(MAX_FILES, || None);
    }
    match (FIRST..MAX_FILES).find(|&h| files[h].is_none()) {
        Some(h) => {
            files[h] = Some(f);
            h as c_long
        }
        None => -1,
    }
}

fn with<R>(h: c_int, f: impl FnOnce(&mut File) -> R) -> Option<R> {
    let mut files = FILES.lock().unwrap();
    files.get_mut(h as usize).and_then(|e| e.as_mut()).map(f)
}

pub fn close(h: c_int) -> c_long {
    let mut files = FILES.lock().unwrap();
    match files.get_mut(h as usize).and_then(Option::take) {
        Some(_) => 0,
        None => -1,
    }
}

pub fn read(h: c_int, buf: *mut c_void, total: c_long) -> c_long {
    if buf.is_null() || total < 0 {
        return -1;
    }
    let out = unsafe { std::slice::from_raw_parts_mut(buf as *mut u8, total as usize) };
    with(h, |f| {
        let mut done = 0;
        while done < out.len() {
            match f.read(&mut out[done..]) {
                Ok(0) => break,
                Ok(n) => done += n,
                Err(_) => return -1,
            }
        }
        done as c_long
    })
    .unwrap_or(-1)
}

pub fn write(h: c_int, buf: *const c_void, total: c_long) -> c_long {
    if buf.is_null() || total < 0 {
        return -1;
    }
    let data = unsafe { std::slice::from_raw_parts(buf as *const u8, total as usize) };
    match h {
        1 => {
            let _ = std::io::stdout().write_all(data);
            let _ = std::io::stdout().flush();
            total
        }
        2 => {
            let _ = std::io::stderr().write_all(data);
            total
        }
        _ => with(h, |f| if f.write_all(data).is_ok() { total } else { -1 }).unwrap_or(-1),
    }
}

/// whence: 0=SET 1=CUR 2=END. 성공 0
pub fn seek(h: c_int, offset: c_long, whence: c_int) -> c_long {
    let to = match whence {
        0 if offset >= 0 => SeekFrom::Start(offset as u64),
        1 => SeekFrom::Current(offset),
        2 => SeekFrom::End(offset),
        _ => return -1,
    };
    with(h, |f| if f.seek(to).is_ok() { 0 } else { -1 }).unwrap_or(-1)
}

pub fn tell(h: c_int) -> c_long {
    with(h, |f| f.stream_position().map_or(-1, |p| p as c_long)).unwrap_or(-1)
}

/// 대상 파일을 buffer 내용으로 바꾼다. 실패하면 대상은 그대로다
fn replace(p: &str, data: &[u8]) -> bool {
    let tmp = format!("{p}.tmp");
    let ok = File::create(&tmp).and_then(|mut f| {
        f.write_all(data)?;
        f.sync_all()
    });
    if ok.is_err() || std::fs::rename(&tmp, p).is_err() {
        let _ = std::fs::remove_file(&tmp);
        return false;
    }
    true
}

pub fn replace_start(p: *const c_char, buffer: *const c_void, size: c_long) -> c_long {
    let Some(p) = path(p) else { return -1 };
    if size < 0 || (buffer.is_null() && size > 0) {
        return -1;
    }
    let data = if size == 0 { &[][..] } else { unsafe { std::slice::from_raw_parts(buffer as *const u8, size as usize) } };
    let result = if replace(&p, data) { 1 } else { -1 };
    let mut jobs = JOBS.lock().unwrap();
    let job = match jobs.iter().position(Option::is_none) {
        Some(j) => j,
        None => {
            jobs.push(None);
            jobs.len() - 1
        }
    };
    jobs[job] = Some(result);
    job as c_long
}

/// 진행 중 0, 성공 1, 실패·잘못된 번호 -1(작업은 시작할 때 끝난다)
pub fn job_poll(job: c_long) -> c_long {
    let jobs = JOBS.lock().unwrap();
    jobs.get(job as usize).copied().flatten().unwrap_or(-1)
}

/// 성공 0, 실패·잘못된 번호 -1. 번호를 놓는다
pub fn job_wait(job: c_long) -> c_long {
    let mut jobs = JOBS.lock().unwrap();
    match jobs.get_mut(job as usize).and_then(Option::take) {
        Some(1) => 0,
        _ => -1,
    }
}
