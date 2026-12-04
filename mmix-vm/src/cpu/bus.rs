//! CPU 바깥의 메모리와 장치. 주소는 CPU가 접근 크기에 맞춰 정렬해서 넘긴다(MMIX는 하위 비트를 무시한다).
//! 값은 MMIX 값 그대로다. 낮은 주소의 바이트가 상위 바이트(빅엔디언)이고, 읽은 값은 0으로 확장한다.

/// 접근 크기
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Size {
    Byte = 1,
    Wyde = 2,
    Tetra = 4,
    Octa = 8,
}

impl Size {
    pub const fn bytes(self) -> u64 {
        self as u64
    }

    /// 이 크기로 정렬한 주소
    pub const fn align(self, addr: u64) -> u64 {
        addr & !(self.bytes() - 1)
    }
}

/// 버스 접근 실패. 없는 주소나 장치 오류다.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct BusError;

pub trait Bus {
    /// 명령어 하나(4바이트 정렬 주소)
    fn fetch(&mut self, addr: u64) -> Result<u32, BusError>;
    /// 정렬된 주소에서 `size`만큼 읽어 0으로 확장한 값
    fn load(&mut self, addr: u64, size: Size) -> Result<u64, BusError>;
    /// 정렬된 주소에 `value`의 하위 `size` 바이트를 쓴다
    fn store(&mut self, addr: u64, size: Size, value: u64) -> Result<(), BusError>;

    /// 캐시 관리 명령의 알림. `addr`부터 `len`바이트 범위다. 캐시가 없는 버스는 무시한다.
    fn cache_op(&mut self, op: CacheOp, addr: u64, len: u64) {
        let _ = (op, addr, len);
    }

    /// 같은 주소가 다른 코드를 가리키게 되면(부트 겹침 해제 등) 바뀌는 값. CPU는 바뀌면 읽어 둔 명령을 버린다
    fn code_generation(&self) -> u64 {
        0
    }

    /// 실행을 맡긴 쪽이 확인할 일이 생겼다(시스템 제어의 꺼짐·폴트 등). `Cpu::run`이 그 명령 뒤에 돌아온다
    fn pending(&self) -> bool {
        false
    }

    /// 번역 코드가 RAM을 직접 읽고 쓸 수 있게 내주는 정보. 없으면 `Cpu::run`이 번역을 쓰지 않는다
    fn ram_view(&mut self) -> Option<RamView> {
        None
    }
}

/// RAM의 호스트 메모리 배치. 주소는 `Cpu::run` 한 번 동안 바뀌지 않아야 한다.
/// RAM [0, size)는 64 KB 덩어리로 나뉘고, `chunks`는 덩어리마다 첫 바이트의 주소(아직 잡지 않았으면 0)를 담은 표다.
/// 값은 빅엔디언이다. `boot`가 가리키는 bool이 참이면 [0, 2^16)은 RAM이 아니다(부트 ROM)
#[derive(Clone, Copy, Debug)]
pub struct RamView {
    pub chunks: u64,
    pub size: u64,
    pub boot: u64,
}

/// 캐시 관리 명령 종류
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum CacheOp {
    /// PRELD: 곧 읽을 데이터
    PreloadData,
    /// PREGO: 곧 실행할 명령
    PreloadInstruction,
    /// PREST: 곧 덮어쓸 데이터(이전 내용은 필요 없다)
    PrestoreData,
    /// SYNCD: 데이터 캐시 내용을 메모리에 반영
    SyncData,
    /// SYNCID: 데이터 반영 뒤 명령 캐시를 메모리와 맞춘다
    SyncInstruction,
}
