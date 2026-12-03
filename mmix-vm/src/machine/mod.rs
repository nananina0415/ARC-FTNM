//! 흉내 내는 보드: CPU, 시스템 버스(RAM과 MMIO 장치). 계획은 mmix-vm/DEVICE_PLAN.md, 호스트 연결은 HOST_PLAN.md.

pub mod audio;
pub mod bus;
pub mod console;
pub mod fault;
pub mod frame;
pub mod hdmi;
pub mod map;
pub mod ram;
pub mod render;
pub mod rom;
pub mod sd;
pub mod sys;
pub mod timer;
pub mod usb;

use crate::board;
use crate::cpu::{Config, Cpu, Fault, Stop};
use crate::host::{self, Shared};
use bus::SystemBus;
use rom::BootRom;
use sd::{SdCard, SdSpi};
use std::fs::File;
use std::sync::Arc;
use std::sync::atomic::Ordering;
use std::time::{Duration, Instant};
use sys::SysEvent;

/// 실행이 끝난 이유
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum End {
    /// TRAP 0,0,0
    Halt,
    /// CPU가 멈췄다(명령·메모리 오류)
    CpuFault(Fault),
    /// 시스템 제어 FAULT에 쓴 오류 코드
    Fault(u16),
    /// 꺼짐: 시스템 제어 OFF, P 버튼 3초, 호스트의 끄기 요청
    Off,
    /// 정한 명령 수를 다 실행했다
    Limit,
}

/// 호스트 쪽 일을 확인하는 명령 간격
const HOST_CHECK: u64 = 4096;
/// HDMI 화면 갱신 간격(60 Hz)
const VSYNC: Duration = Duration::from_nanos(16_666_667);
/// P 버튼을 이만큼 누르면 꺼진다
const P_HOLD: Duration = Duration::from_secs(3);

/// 호스트 연결 상태(화면 갱신, P 버튼)
struct HostState {
    shared: Arc<Shared>,
    next_vsync: Instant,
    /// 마지막으로 넘긴 HDMI 요청 번호
    serial: u64,
    p_since: Option<Instant>,
    /// 꺼짐에 쓴 누름이라 뗄 때 뗌 표시를 내지 않는다
    p_consumed: bool,
}

pub struct Machine {
    pub cpu: Cpu,
    pub bus: SystemBus,
    host: Option<HostState>,
    /// 입력 스크립트: (명령 수, 그때부터의 USB 입력 비트). 명령 수 순서
    script: Vec<(u64, u32)>,
    next_script: usize,
    /// 실행 수·PC 표본·호스트 일(stats 기능)
    #[cfg(feature = "stats")]
    pub stats: crate::stats::MachineStats,
}

impl Machine {
    /// 리셋 상태의 보드. RAM 크기는 보드의 MEM_SIZE. `sd`는 SD 카드 디스크 이미지(없으면 카드 없음)
    pub fn new(rom: BootRom, sd: Option<File>) -> Machine {
        let sd = SdSpi::new(sd.map(SdCard::new));
        Machine {
            cpu: Cpu::new(Config::default()),
            bus: SystemBus::new(board::MEM_SIZE, rom, sd),
            host: None,
            script: Vec::new(),
            next_script: 0,
            #[cfg(feature = "stats")]
            stats: crate::stats::MachineStats::new(),
        }
    }

    /// 입력 스크립트: 실행한 명령 수가 각 항목의 수에 이르면 USB 조이스틱 입력을 그 비트(host::input)로 바꾼다.
    /// 호스트 입력이 있으면 함께 OR한다. 같은 실행을 재현하는 측정용이다
    pub fn set_input_script(&mut self, mut script: Vec<(u64, u32)>) {
        script.sort_by_key(|&(at, _)| at);
        self.script = script;
        self.next_script = 0;
    }

    /// 화면·입력 연결: 60 Hz마다 화면을 `shared`에 쓰고, USB 조이스틱 입력을 `shared`에서 읽는다
    pub fn connect_host(&mut self, shared: Arc<Shared>) {
        self.bus.usb = usb::UsbHid::new(Some(shared.clone()));
        self.host = Some(HostState {
            shared,
            next_vsync: Instant::now(),
            serial: u64::MAX,
            p_since: None,
            p_consumed: false,
        });
    }

    /// 명령을 `limit`개(없으면 끝날 때까지) 실행한다. 끝나면 콘솔에 남은 글자를 내보낸다
    pub fn run(&mut self, limit: Option<u64>) -> End {
        let end = self.run_inner(limit);
        self.bus.console.flush();
        end
    }

    fn run_inner(&mut self, limit: Option<u64>) -> End {
        let mut n = 0u64;
        let mut next_input = self.script.get(self.next_script).map_or(u64::MAX, |&(at, _)| at);
        loop {
            if limit.is_some_and(|l| n >= l) {
                return End::Limit;
            }
            if n >= next_input {
                self.bus.usb.script = Some(self.script[self.next_script].1);
                self.next_script += 1;
                next_input = self.script.get(self.next_script).map_or(u64::MAX, |&(at, _)| at);
            }
            // 다음 확인 지점(입력 스크립트, 명령 수 한도, 호스트 일)까지 CPU가 한 번에 실행한다
            let mut until = next_input.min((n / HOST_CHECK + 1) * HOST_CHECK);
            if let Some(l) = limit {
                until = until.min(l);
            }
            // PC 표본: 명령 번호(1부터)가 간격의 배수인 명령 앞에서 PC를 센다
            #[cfg(feature = "stats")]
            {
                use crate::stats::PC_SAMPLE_INTERVAL as I;
                if (n + 1) % I == 0 {
                    *self.stats.pcs.entry(self.cpu.pc).or_insert(0) += 1;
                    until = until.min(n + 1);
                } else {
                    until = until.min((n + 1) / I * I + I - 1);
                }
            }
            let (done, result) = self.cpu.run(&mut self.bus, until - n);
            n += done;
            #[cfg(feature = "stats")]
            {
                self.stats.executed += done;
            }
            match result {
                Ok(()) => {}
                Err(Stop::Halt) => return End::Halt,
                Err(Stop::Fault(f)) => return End::CpuFault(f),
            }
            if let Some(e) = self.bus.sys.take_event() {
                return match e {
                    SysEvent::Fault(code) => End::Fault(code),
                    SysEvent::Off => End::Off,
                };
            }
            if n % HOST_CHECK == 0 && self.host_tick() {
                return End::Off;
            }
        }
    }

    /// 호스트 쪽 일: 화면 갱신, P 버튼, 끄기 요청. 꺼져야 하면 참
    fn host_tick(&mut self) -> bool {
        #[cfg(feature = "stats")]
        {
            self.stats.host_ticks += 1;
        }
        let Some(h) = &mut self.host else { return false };
        if h.shared.quit.load(Ordering::Relaxed) {
            return true;
        }
        let now = Instant::now();
        if now >= h.next_vsync {
            let serial = self.bus.hdmi.serial();
            match self.bus.hdmi.composite() {
                // 변환기의 프레임은 새로 요청됐을 때만 넘기고 화면 스레드가 합친다
                Some(c) => {
                    if serial != h.serial {
                        h.shared.publish_composite(c.clone());
                    }
                }
                // RAM의 프레임은 게스트가 언제든 바꾸므로 매번 읽는다
                None => h.shared.publish_pixels(|out| self.bus.hdmi.scanout(&self.bus.ram, out)),
            }
            h.serial = serial;
            h.next_vsync = (h.next_vsync + VSYNC).max(now);
            #[cfg(feature = "stats")]
            {
                self.stats.scanouts += 1;
                self.stats.scanout_ns += now.elapsed().as_nanos() as u64;
            }
        }
        // P 버튼(mmix-fpga/pseudo/power/power.pseudo PowerControl): 3초 누르면 꺼짐, 짧게 눌렀다 떼면 뗌 표시
        if h.shared.input() & host::input::P != 0 {
            let since = *h.p_since.get_or_insert(now);
            if !h.p_consumed && now - since >= P_HOLD {
                h.p_consumed = true;
                return true;
            }
        } else if h.p_since.take().is_some() {
            if !std::mem::take(&mut h.p_consumed) {
                self.bus.usb.p_released = true;
            }
        }
        false
    }
}
