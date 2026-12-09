//! 소리(cpal, ALSA). mmix-vm 소리 엔진(mmix-vm/src/host/audio.rs)에서 FPGA 믹서·OPL3를 흉내 내는 부분을 쓴다.
//!   OPL3: opal_nrp를 출력 샘플레이트로 돌린다.
//!   효과음: 버퍼(16비트 스테레오)를 재생 요청 순서대로 잇는다. 재생 중에 온 요청은 하나만 기다리고(새 요청이 덮어쓴다),
//!           샘플레이트(11025 Hz)는 보간 없이 누산기로 맞춘다(mmix-fpga/pseudo/audio/mixer.pseudo).
//!   섞기: 효과음 + OPL을 16비트로 자른다.
//!   비프(완료음·동작 중 비프)는 파이에서 내지 않는다(lib.rs sys_beep).
//! 출력 스트림은 처음 소리를 낼 때 연다. 열지 못하면(HDMI 소리는 모니터가 꺼지면 없다) 소리 없이 돌다가 2초 뒤 다시 연다.
//! 다시 열 때는 기억해 둔 OPL3 레지스터 값을 먼저 써서 악기 설정을 되살린다.

use cpal::traits::{DeviceTrait, HostTrait, StreamTrait};
use cpal::{BufferSize, FromSample, SampleFormat, SizedSample, StreamConfig, SupportedBufferSize};
use std::sync::Mutex;
use std::sync::atomic::{AtomicU32, Ordering};
use std::sync::mpsc::{Receiver, Sender, channel};
use std::thread::JoinHandle;
use std::time::{Duration, Instant};

/// 효과음 샘플레이트(kernel/device/audio.h AUDIO_SAMPLE_RATE)
const SFX_RATE: u32 = 11025;

enum Event {
    Opl(u16, u8),
    Sfx(Vec<(i16, i16)>),
}

/// 소리 스레드와 그 연결
struct Audio {
    tx: Sender<Event>,
    stop: Sender<()>,
    thread: JoinHandle<()>,
    started: Instant,
}

static AUDIO: Mutex<Option<Audio>> = Mutex::new(None);
static REQUESTED_PERIOD_FRAMES: AtomicU32 = AtomicU32::new(0);

#[unsafe(no_mangle)]
pub extern "C" fn nnix_pi_request_realtime_audio(period_frames: u32) {
    REQUESTED_PERIOD_FRAMES.store(period_frames, Ordering::Relaxed);
}
/// 마지막으로 쓴 OPL3 레지스터 값(9비트 주소)과 쓴 적이 있는지
static OPL_REGS: Mutex<[(bool, u8); 512]> = Mutex::new([(false, 0); 512]);
/// 소리를 열지 못한 것을 이미 알렸는지(다시 열 때까지 한 번만 알린다)
static REPORTED: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);

/// 소리 스레드에 보낸다(처음이면 연다)
fn send(e: Event) {
    let mut a = AUDIO.lock().unwrap();
    // 열지 못하고 끝난 소리 스레드는 2초 뒤 다시 띄운다
    if a.as_ref().is_some_and(|x| x.thread.is_finished() && x.started.elapsed() >= Duration::from_secs(2)) {
        *a = None;
    }
    if a.is_none() {
        let (tx, rx) = channel();
        let (stop, stop_rx) = channel();
        let thread = std::thread::spawn(move || {
            // 스트림은 Send가 아니라 이 스레드가 쥐고 있다가 멈춤 요청에 놓는다
            match open(rx) {
                Ok(stream) => {
                    REPORTED.store(false, std::sync::atomic::Ordering::Relaxed);
                    let _ = stop_rx.recv();
                    drop(stream);
                }
                Err(e) => {
                    if !REPORTED.swap(true, std::sync::atomic::Ordering::Relaxed) {
                        eprintln!("nnix-pi: 소리를 낼 수 없다: {e}");
                    }
                }
            }
        });
        for (reg, &(set, val)) in OPL_REGS.lock().unwrap().iter().enumerate() {
            if set {
                let _ = tx.send(Event::Opl(reg as u16, val));
            }
        }
        *a = Some(Audio { tx, stop, thread, started: Instant::now() });
    }
    let _ = a.as_ref().unwrap().tx.send(e);
}

pub fn opl(reg: u16, data: u8) {
    OPL_REGS.lock().unwrap()[(reg & 0x1ff) as usize] = (true, data);
    send(Event::Opl(reg, data));
}

pub fn sfx(samples: &[i16]) {
    let s: Vec<(i16, i16)> = samples.chunks_exact(2).map(|c| (c[0], c[1])).collect();
    send(Event::Sfx(s));
}

/// 다른 실행 파일로 바뀌기 전에 출력 장치를 놓는다
pub fn shutdown() {
    if let Some(a) = AUDIO.lock().unwrap().take() {
        let _ = a.stop.send(());
        let _ = a.thread.join();
    }
}

struct Sfx {
    samples: Vec<(i16, i16)>,
}

struct Engine {
    rx: Receiver<Event>,
    rate: u32,
    opl: opal_nrp::Opal,
    current: Option<Sfx>,
    next: Option<Sfx>,
    index: usize,
    acc: u64,
}

impl Engine {
    fn new(rx: Receiver<Event>, rate: u32) -> Engine {
        Engine {
            rx,
            rate,
            opl: opal_nrp::Opal::new(rate),
            current: None,
            next: None,
            index: 0,
            acc: 0,
        }
    }

    fn drain(&mut self) {
        while let Ok(e) = self.rx.try_recv() {
            match e {
                Event::Opl(reg, val) => self.opl.write(reg, val),
                Event::Sfx(samples) if !samples.is_empty() => {
                    let sfx = Sfx { samples };
                    if self.current.is_none() {
                        self.current = Some(sfx);
                        self.index = 0;
                    } else {
                        self.next = Some(sfx);
                    }
                }
                Event::Sfx(_) => {}
            }
        }
    }

    fn sfx_sample(&mut self) -> (i32, i32) {
        let Some(s) = &self.current else { return (0, 0) };
        let (l, r) = s.samples[self.index];
        self.acc += SFX_RATE as u64;
        while self.acc >= self.rate as u64 {
            self.acc -= self.rate as u64;
            self.index += 1;
            if self.index >= self.current.as_ref().unwrap().samples.len() {
                self.current = self.next.take();
                self.index = 0;
                if self.current.is_none() {
                    break;
                }
            }
        }
        (l as i32, r as i32)
    }

    fn frame(&mut self) -> (i16, i16) {
        let (sl, sr) = self.sfx_sample();
        let (ol, or) = self.opl.sample();
        let clamp = |v: i32| v.clamp(i16::MIN as i32, i16::MAX as i32) as i16;
        (clamp(sl + ol as i32), clamp(sr + or as i32))
    }
}

fn open(rx: Receiver<Event>) -> Result<cpal::Stream, String> {
    let host = cpal::default_host();
    let device = host.default_output_device().ok_or("소리 출력 장치가 없다")?;
    let supported = device.default_output_config().map_err(|e| e.to_string())?;
    let format = supported.sample_format();
    let mut config = supported.config();
    let period_frames = REQUESTED_PERIOD_FRAMES.load(Ordering::Relaxed);
    if period_frames != 0 {
        if let SupportedBufferSize::Range { min, max } = *supported.buffer_size() {
            config.buffer_size = BufferSize::Fixed(period_frames.clamp(min, max));
        }
    }
    let engine = Engine::new(rx, config.sample_rate);
    let stream = match format {
        SampleFormat::F32 => build::<f32>(&device, config, engine),
        SampleFormat::I16 => build::<i16>(&device, config, engine),
        SampleFormat::U16 => build::<u16>(&device, config, engine),
        SampleFormat::I32 => build::<i32>(&device, config, engine),
        f => return Err(format!("지원하지 않는 출력 형식 {f:?}")),
    }?;
    stream.play().map_err(|e| e.to_string())?;
    Ok(stream)
}

fn build<T>(device: &cpal::Device, config: StreamConfig, mut engine: Engine) -> Result<cpal::Stream, String>
where
    T: SizedSample + FromSample<i16>,
{
    let channels = config.channels as usize;
    let mut request_priority = REQUESTED_PERIOD_FRAMES.load(Ordering::Relaxed) != 0;
    device
        .build_output_stream(
            config,
            move |out: &mut [T], _: &cpal::OutputCallbackInfo| {
                if request_priority {
                    // ALSA가 출력 스레드를 따로 만들므로 첫 콜백에서 그 스레드의 우선순위를 설정한다.
                    request_priority = false;
                    let mut priority: libc::sched_param = unsafe { std::mem::zeroed() };
                    priority.sched_priority = 1;
                    let error = unsafe {
                        libc::pthread_setschedparam(libc::pthread_self(), libc::SCHED_FIFO, &priority)
                    };
                    if error != 0 {
                        eprintln!("nnix-pi: 오디오 스레드 우선순위 설정 실패: {}", std::io::Error::from_raw_os_error(error));
                    }
                }
                engine.drain();
                for frame in out.chunks_mut(channels) {
                    let (l, r) = engine.frame();
                    for (i, s) in frame.iter_mut().enumerate() {
                        *s = T::from_sample(if i % 2 == 0 { l } else { r });
                    }
                }
            },
            |e| eprintln!("nnix-pi: 소리 출력 오류: {e}"),
            None,
        )
        .map_err(|e| e.to_string())
}
