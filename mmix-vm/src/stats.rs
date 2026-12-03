//! 성능 측정용 계수(`stats` 기능으로 빌드할 때만 센다). 측정 계획과 결과는 mmix-vm/PERF_PLAN.md.
//! 해석기(opcode별 실행 수), 버스(RAM·MMIO 접근), 기계 스레드의 호스트 일(화면 스캔아웃), 게스트 PC 표본을 센다.

use std::collections::HashMap;

/// 게스트 PC를 이 명령 수마다 하나씩 표본으로 남긴다
pub const PC_SAMPLE_INTERVAL: u64 = 1024;

pub struct BusStats {
    /// 명령 읽기(fetch) 수. RAM load 수에도 들어 있다
    pub fetch: u64,
    pub ram_load: u64,
    pub ram_store: u64,
    /// 장치별 MMIO 읽기·쓰기(machine::map::Target 순서)
    pub mmio_read: [u64; 16],
    pub mmio_write: [u64; 16],
}

impl BusStats {
    pub fn new() -> BusStats {
        BusStats { fetch: 0, ram_load: 0, ram_store: 0, mmio_read: [0; 16], mmio_write: [0; 16] }
    }
}

impl Default for BusStats {
    fn default() -> Self {
        BusStats::new()
    }
}

pub struct MachineStats {
    /// 실행한 명령 수
    pub executed: u64,
    /// host_tick 호출 수
    pub host_ticks: u64,
    /// 화면 스캔아웃(HDMI 프레임 → 호스트 화면 버퍼) 횟수와 걸린 시간
    pub scanouts: u64,
    pub scanout_ns: u64,
    /// 게스트 PC 표본: PC → 횟수
    pub pcs: HashMap<u64, u64>,
}

impl MachineStats {
    pub fn new() -> MachineStats {
        MachineStats { executed: 0, host_ticks: 0, scanouts: 0, scanout_ns: 0, pcs: HashMap::new() }
    }
}

impl Default for MachineStats {
    fn default() -> Self {
        MachineStats::new()
    }
}
