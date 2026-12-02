//! 소리 출력(cpal). 기계가 보낸 AudioEvent로 FPGA 믹서·OPL3·비프와 같은 소리를 만든다.
//!   OPL3: opal_nrp를 호스트 출력 샘플레이트로 돌린다.
//!   효과음: 버퍼(16비트 스테레오)를 재생 요청 순서대로 잇는다. 재생 중에 온 요청은 하나만 기다리고(새 요청이 덮어쓴다),
//!           샘플레이트는 보간 없이 누산기로 맞춘다(누산기 += 버퍼 샘플레이트, 출력 샘플레이트 이상이면 다음 샘플).
//!           mmix-fpga/pseudo/audio/mixer.pseudo
//!   섞기: 효과음 + OPL을 16비트로 자른다.
//!   비프: 울리는 동안 믹서 대신 ±0x0800 사각파. 한 번 = 약 166 ms 소리 + 166 ms 쉼(mmix-fpga/pseudo/power/power.pseudo Beeper)
//!         완료음(BEEP n) 약 385 Hz n번, 동작 중 비프 약 769 Hz를 약 3초(18구간)마다 1번

use super::AudioEvent;
use cpal::traits::{DeviceTrait, HostTrait, StreamTrait};
use cpal::{FromSample, SampleFormat, SizedSample, Stream, StreamConfig};
use std::sync::mpsc::Receiver;

/// FPGA 비프 구간 2^22 화소 클록(25.2 MHz)
const BEEP_SEGMENT_S: f64 = 4_194_304.0 / 25_200_000.0;
/// 사각파 주기 2^16, 2^15 화소 클록
const DONE_HZ: f64 = 25_200_000.0 / 65_536.0;
const BUSY_HZ: f64 = 25_200_000.0 / 32_768.0;
const BEEP_LEVEL: i32 = 0x0800;
/// 동작 중 비프는 18구간마다
const HEARTBEAT_SEGMENTS: u64 = 18;

struct Sfx {
    samples: Vec<(i16, i16)>,
    rate: u32,
}

struct Beep {
    /// 남은 완료음 횟수
    pending: u8,
    heartbeat: bool,
    /// 지금 내는 소리(주파수 Hz)와 남은 구간 수(소리·쉼을 번갈아)
    tone: Option<f64>,
    segments_left: u64,
    /// 구간 안 위치(샘플)
    pos: u64,
    /// 동작 중 비프 사이를 센다(구간)
    idle_segments: u64,
}

struct Engine {
    rx: Receiver<AudioEvent>,
    rate: u32,
    opl: opal_nrp::Opal,
    current: Option<Sfx>,
    next: Option<Sfx>,
    index: usize,
    acc: u64,
    beep: Beep,
    segment: u64,
}

impl Engine {
    fn new(rx: Receiver<AudioEvent>, rate: u32) -> Engine {
        Engine {
            rx,
            rate,
            opl: opal_nrp::Opal::new(rate),
            current: None,
            next: None,
            index: 0,
            acc: 0,
            beep: Beep { pending: 0, heartbeat: false, tone: None, segments_left: 0, pos: 0, idle_segments: 0 },
            segment: ((BEEP_SEGMENT_S * rate as f64) as u64).max(1),
        }
    }

    fn drain(&mut self) {
        while let Ok(e) = self.rx.try_recv() {
            match e {
                AudioEvent::Opl(reg, val) => self.opl.write(reg, val),
                AudioEvent::Sfx(samples, rate) if !samples.is_empty() => {
                    let sfx = Sfx { samples, rate: rate.max(1) };
                    if self.current.is_none() {
                        self.current = Some(sfx);
                        self.index = 0;
                    } else {
                        self.next = Some(sfx);
                    }
                }
                AudioEvent::Sfx(..) => {}
                AudioEvent::Beep(n) => self.beep.pending = self.beep.pending.saturating_add(n),
                AudioEvent::Heartbeat(on) => self.beep.heartbeat = on,
            }
        }
    }

    /// 지금 효과음 샘플을 내고 누산기로 다음 샘플로 넘어간다
    fn sfx_sample(&mut self) -> (i32, i32) {
        let Some(s) = &self.current else { return (0, 0) };
        let (l, r) = s.samples[self.index];
        self.acc += s.rate as u64;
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

    /// 비프 상태를 한 샘플 진행하고, 울리는 중이면 사각파 값
    fn beep_sample(&mut self) -> Option<i32> {
        let b = &mut self.beep;
        if b.segments_left == 0 {
            // 새로 울릴 것: 완료음이 먼저, 그다음 동작 중 비프
            if b.pending > 0 {
                b.pending -= 1;
                b.tone = Some(DONE_HZ);
                b.segments_left = 2;
                b.pos = 0;
            } else if b.heartbeat && b.idle_segments >= HEARTBEAT_SEGMENTS {
                b.idle_segments = 0;
                b.tone = Some(BUSY_HZ);
                b.segments_left = 2;
                b.pos = 0;
            } else {
                b.pos += 1;
                if b.pos >= self.segment {
                    b.pos = 0;
                    b.idle_segments += 1;
                }
                return None;
            }
        }
        // 둘째 구간(쉼)이면 소리 없이 믹서를 그대로 낸다
        let sounding = b.segments_left == 2;
        let tone = b.tone.unwrap_or(DONE_HZ);
        let value = if sounding {
            let phase = (b.pos as f64 * tone / self.rate as f64).fract();
            Some(if phase < 0.5 { BEEP_LEVEL } else { -BEEP_LEVEL })
        } else {
            None
        };
        b.pos += 1;
        if b.pos >= self.segment {
            b.pos = 0;
            b.segments_left -= 1;
            b.idle_segments += 1;
        }
        value
    }

    fn frame(&mut self) -> (i16, i16) {
        let (sl, sr) = self.sfx_sample();
        let (ol, or) = self.opl.sample();
        let clamp = |v: i32| v.clamp(i16::MIN as i32, i16::MAX as i32) as i16;
        let mixed = (clamp(sl + ol as i32), clamp(sr + or as i32));
        match self.beep_sample() {
            Some(v) => (v as i16, v as i16),
            None => mixed,
        }
    }
}

/// 기본 출력 장치로 소리를 낸다. 돌려받은 Stream을 쥐고 있는 동안 소리가 난다
pub fn start(rx: Receiver<AudioEvent>) -> Result<Stream, String> {
    let host = cpal::default_host();
    let device = host.default_output_device().ok_or("소리 출력 장치가 없다")?;
    let supported = device.default_output_config().map_err(|e| e.to_string())?;
    let format = supported.sample_format();
    let config = supported.config();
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

fn build<T>(device: &cpal::Device, config: StreamConfig, mut engine: Engine) -> Result<Stream, String>
where
    T: SizedSample + FromSample<i16>,
{
    let channels = config.channels as usize;
    device
        .build_output_stream(
            config,
            move |out: &mut [T], _: &cpal::OutputCallbackInfo| {
                engine.drain();
                for frame in out.chunks_mut(channels) {
                    let (l, r) = engine.frame();
                    for (i, s) in frame.iter_mut().enumerate() {
                        // 채널이 둘보다 많으면 왼쪽·오른쪽을 번갈아 둔다
                        *s = T::from_sample(if i % 2 == 0 { l } else { r });
                    }
                }
            },
            |e| eprintln!("mmix-vm: 소리 출력 오류: {e}"),
            None,
        )
        .map_err(|e| e.to_string())
}
