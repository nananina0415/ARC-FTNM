//! MMIX CPU 해석기. 명령 의미와 레지스터 스택은 MMIXware `mmix-sim.w`를 따른다(mmix-vm/CPU_PLAN.md).

pub mod bus;
pub mod disasm;
mod float;
mod fpu;
mod icache;
mod int;
mod jit;
pub mod opcode;
pub mod special;

use bus::{Bus, CacheOp, Size};
use opcode::*;
use special::*;

/// CPU 설정
#[derive(Clone, Debug)]
pub struct Config {
    /// 로컬 레지스터 링의 처음 크기(2의 거듭제곱, 256 이상). 다 차면 RING_MAX까지 두 배씩 늘린다
    pub ring_size: usize,
    /// `#00000000`(TRAP 0,0,0)을 정지로 처리한다(FPGA 런타임 관례)
    pub halt_on_trap0: bool,
    /// 리셋 뒤 rN 값(버전 바이트와 생성 시각). FPGA는 0이다
    pub serial: u64,
    /// `Cpu::run`이 자주 실행하는 블록을 번역해 실행한다(jit.rs). stats 기능은 opcode를 해석기에서 세므로 끈다
    pub jit: bool,
}

impl Default for Config {
    fn default() -> Self {
        Config { ring_size: 256, halt_on_trap0: true, serial: 0, jit: !cfg!(feature = "stats") }
    }
}

/// rQ 비트
pub mod rq {
    /// 기계 바이트의 왼쪽에서 두 번째 비트: rI가 0이 됨
    pub const INTERVAL: u64 = 1 << 6;
}

/// RESUME이 끼워 넣을 명령(ropcode)
#[derive(Clone, Copy, Debug)]
struct Resume {
    rop: u8,
    inst: u32,
    /// rY·rZ 또는 rYY·rZZ
    y: u64,
    z: u64,
    /// ropcode 2가 함께 일으킬 산술 예외(rX의 셋째 바이트)
    exc: u32,
}

const RESUME_AGAIN: u8 = 0;
const RESUME_CONT: u8 = 1;
const RESUME_SET: u8 = 2;
const RESUME_TRANS: u8 = 3;

/// 실행을 멈춘 이유
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Stop {
    /// TRAP 0,0,0 (`halt_on_trap0`)
    Halt,
    Fault(Fault),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Fault {
    /// 명령을 읽지 못했다
    Fetch { loc: u64 },
    /// 데이터 읽기·쓰기 실패(레지스터 스택 spill·fill 포함)
    Memory { loc: u64, addr: u64 },
    /// 형식이 잘못된 명령
    Illegal { loc: u64, inst: u32 },
}

/// 결과를 쓸 레지스터
#[derive(Clone, Copy, Debug)]
enum Dest {
    Global(usize),
    /// 로컬 링의 칸 번호
    Local(usize),
}

/// 실행 중인 명령 하나의 피연산자와 결과. 이름은 mmix-sim.w의 변수와 같다.
struct Ctx {
    loc: u64,
    inst: u32,
    op: u8,
    xx: usize,
    yy: usize,
    zz: usize,
    yz: u64,
    /// 결과
    x: u64,
    y: u64,
    z: u64,
    /// 보조 결과
    a: u64,
    /// $X 또는 셋째 피연산자
    b: u64,
    /// y + z (메모리 주소)
    w: u64,
    /// 이 명령이 낸 산술 예외(special::exc)
    exc: u32,
    dest: Option<Dest>,
}

pub struct Cpu {
    /// 특수 레지스터(0..32)와 전역 레지스터(G..256)
    pub g: [u64; 256],
    /// 로컬 레지스터 링. 칸 i(절대 위치)는 l[i & lmask]이고, 다 차면 늘린다(`make_room`)
    l: Vec<u64>,
    /// l의 시작 주소(번역 코드가 링을 직접 읽고 쓴다). l을 다시 잡을 때 고친다
    l_base: usize,
    lmask: u32,
    /// rL, rG
    big_l: u32,
    big_g: u32,
    /// rO/8, rS/8 (링 크기로 나머지를 취해 쓴다)
    o: u32,
    s: u32,
    /// 다음 명령 주소
    pub pc: u64,
    pub config: Config,
    /// 다음 step에서 실행할 RESUME 명령
    resume: Option<Resume>,
    /// 마지막 GET rQ 때의 rQ. 그 뒤 1이 된 비트는 PUT rQ가 지우지 못한다
    rq_seen: u64,
    /// 리셋 뒤 실행한 명령 수. rC·rI·rU는 명령마다 갱신하지 않고 이것으로 계산한다(`special`)
    icount: u64,
    /// rC = rc_base + icount
    rc_base: u64,
    /// rI = ri_base - (icount - ri_mark). icount가 ri_hit가 되는 명령에서 rI가 1→0이 되어 rQ에 interval 비트를 세운다
    ri_base: u64,
    ri_mark: u64,
    ri_hit: u64,
    /// rU의 패턴·마스크·OS 비트가 모두 0이면 모든 양수 주소 명령을 세므로 icount로 계산한다:
    /// count = ru_base + (icount - ru_mark) - ru_skip(음수 주소 명령 수). 아니면 g[RU]를 명령마다 센다(ru_exact)
    ru_exact: bool,
    ru_base: u64,
    ru_mark: u64,
    ru_skip: u64,
    /// 다음 step 앞에서 RESUME 끼워 넣기나 rQ∧rK(동적 trap)를 확인해야 한다. 두 상태를 바꾸는 곳에서 세운다
    attention: bool,
    /// 읽어 둔 명령어
    icache: icache::ICache,
    /// 블록 번역기. 끄면 None
    jit: Option<Box<jit::Jit>>,
    /// 번역 코드·helper가 멈춘 이유와 helper의 실패 표시
    jit_stop: Option<Stop>,
    jit_status: u32,
    /// 블록 출구가 다음 블록으로 이어 갈 수 있는 icount 상한(그 블록이 끝나도 명령 수 한도·rI 기한을 넘지 않는다)
    jit_limit: u64,
    /// 블록이 비어 있는 출구 칸으로 나갔으면 칸 번호 + 1. 다음에 찾은 블록을 그 칸에 잇는다
    jit_link: u64,
    /// 번역 코드가 읽는 RAM 덩어리 표, RAM 크기, 부트 겹침 표시 주소, 코드 페이지 비트 표 주소. `run`이 들어올 때 정한다
    jit_chunks: u64,
    jit_ram_size: u64,
    jit_boot: u64,
    jit_code_bits: u64,
    /// opcode별 실행 수(stats 기능)
    #[cfg(feature = "stats")]
    pub opcodes: Box<[u64; 256]>,
}

impl Cpu {
    pub fn new(config: Config) -> Cpu {
        assert!(config.ring_size >= 256 && config.ring_size.is_power_of_two(), "링 크기는 256 이상의 2의 거듭제곱");
        let jit = if config.jit { jit::Jit::new().map(Box::new) } else { None };
        let mut cpu = Cpu {
            g: [0; 256],
            l: vec![0; config.ring_size],
            l_base: 0,
            lmask: (config.ring_size - 1) as u32,
            big_l: 0,
            big_g: 255,
            o: 0,
            s: 0,
            pc: 0,
            config,
            resume: None,
            rq_seen: 0,
            icount: 0,
            rc_base: 0,
            ri_base: 0,
            ri_mark: 0,
            ri_hit: 0,
            ru_exact: false,
            ru_base: 0,
            ru_mark: 0,
            ru_skip: 0,
            attention: false,
            icache: icache::ICache::new(),
            jit,
            jit_stop: None,
            jit_status: 0,
            jit_limit: 0,
            jit_link: 0,
            jit_chunks: 0,
            jit_ram_size: 0,
            jit_boot: 0,
            jit_code_bits: 0,
            #[cfg(feature = "stats")]
            opcodes: Box::new([0; 256]),
        };
        cpu.l_base = cpu.l.as_mut_ptr() as usize;
        cpu.reset();
        cpu
    }

    /// 블록 번역을 끈다(해석기만 쓴다)
    pub fn disable_jit(&mut self) {
        self.jit = None;
    }

    /// FPGA 리셋과 같다: 모든 레지스터 0, L=0, G=255, rO=rS=0, PC=0
    pub fn reset(&mut self) {
        self.g = [0; 256];
        self.l.fill(0);
        self.big_l = 0;
        self.big_g = 255;
        self.o = 0;
        self.s = 0;
        self.g[RG] = 255;
        self.g[RN] = self.config.serial;
        self.pc = 0;
        self.resume = None;
        self.rq_seen = 0;
        self.icount = 0;
        self.rc_base = 0;
        self.ri_base = 0;
        self.ri_mark = 0;
        self.ri_hit = 0;
        self.ru_exact = false;
        self.ru_base = 0;
        self.ru_mark = 0;
        self.ru_skip = 0;
        self.attention = false;
        self.icache.flush();
        if let Some(j) = &mut self.jit {
            j.flush();
        }
    }

    /// 특수 레지스터 값. rC·rI·rU는 실행 명령 수로 계산한다
    pub fn special(&self, r: usize) -> u64 {
        match r {
            RC => self.rc_base.wrapping_add(self.icount),
            RI => self.ri_base.wrapping_sub(self.icount.wrapping_sub(self.ri_mark)),
            RU if !self.ru_exact => {
                let n = self.ru_base.wrapping_add(self.icount.wrapping_sub(self.ru_mark)).wrapping_sub(self.ru_skip);
                n & ((1 << 47) - 1)
            }
            _ => self.g[r],
        }
    }

    /// PUT·리셋 밖에서 rC·rI·rU를 바꾼다(`special`과 짝)
    fn set_counter(&mut self, r: usize, z: u64) {
        match r {
            RC => self.rc_base = z.wrapping_sub(self.icount),
            RI => {
                self.ri_base = z;
                self.ri_mark = self.icount;
                self.ri_hit = self.icount.wrapping_add(z);
            }
            RU => {
                self.g[RU] = z;
                self.ru_exact = z >> 47 != 0;
                self.ru_base = z;
                self.ru_mark = self.icount;
                self.ru_skip = 0;
            }
            _ => {}
        }
    }

    /// 다음 step에서 `inst`를 PC-4에 있던 것처럼 실행하고 그다음은 PC에서 읽는다(RESUME의 ropcode 0과 같다).
    /// 예: mmix-sim처럼 `UNSAVE $255`로 프로그램을 시작한다
    pub fn insert_instruction(&mut self, inst: u32) {
        self.resume = Some(Resume { rop: RESUME_AGAIN, inst, y: 0, z: 0, exc: 0 });
        self.attention = true;
    }

    /// 다음에 실행할 명령이 RESUME으로 끼워 넣은 것이면 그 명령
    pub fn inserted_instruction(&self) -> Option<u32> {
        self.resume.map(|r| r.inst)
    }

    /// 장치의 인터럽트 요청: rQ에 비트를 세운다. rK의 같은 비트가 1이면 다음 step에서 rTT로 간다
    pub fn interrupt(&mut self, bits: u64) {
        self.g[RQ] |= bits;
        self.attention = true;
    }

    /// 레지스터 $r의 현재 값(마진 레지스터는 0)
    #[inline(always)]
    pub fn reg(&self, r: usize) -> u64 {
        if r as u32 >= self.big_g {
            self.g[r]
        } else if (r as u32) < self.big_l {
            self.l[self.ring(r as u32)]
        } else {
            0
        }
    }

    #[inline(always)]
    fn ring(&self, k: u32) -> usize {
        (self.o.wrapping_add(k) & self.lmask) as usize
    }

    #[inline(always)]
    fn write(&mut self, dest: Dest, value: u64) {
        match dest {
            Dest::Global(r) => self.g[r] = value,
            Dest::Local(k) => self.l[k] = value,
        }
    }

    /// 로컬 레지스터 하나를 늘린다
    fn increase_l<B: Bus>(&mut self, bus: &mut B, loc: u64) -> Result<(), Stop> {
        let k = self.ring(self.big_l);
        self.l[k] = 0;
        self.big_l += 1;
        self.g[RL] = self.big_l as u64;
        self.make_room(bus, loc)
    }

    /// 링이 다 찼으면 벡터를 두 배로 늘린다. 링 크기가 RING_MAX면 가장 오래된 칸을 M8[rS]로 내보낸다.
    /// 메모리로 내보내는 곳은 이것과 SAVE뿐이라, 보통은 rS가 움직이지 않고 레지스터 스택이 메모리를 거치지 않는다
    #[inline(always)]
    fn make_room<B: Bus>(&mut self, bus: &mut B, loc: u64) -> Result<(), Stop> {
        if self.s.wrapping_sub(self.o).wrapping_sub(self.big_l) & self.lmask != 0 {
            return Ok(());
        }
        self.grow_ring(bus, loc)
    }

    #[cold]
    fn grow_ring<B: Bus>(&mut self, bus: &mut B, loc: u64) -> Result<(), Stop> {
        let size = self.l.len();
        if size >= RING_MAX {
            return self.stack_store(bus, loc);
        }
        // 칸 번호(절대 위치)를 새 마스크로 다시 놓는다. 살아 있는 칸은 S부터 링 크기만큼이다
        let mut l = vec![0; size * 2];
        let mask = (size * 2 - 1) as u32;
        for j in 0..size as u32 {
            let i = self.s.wrapping_add(j);
            l[(i & mask) as usize] = self.l[(i & self.lmask) as usize];
        }
        self.l = l;
        self.l_base = self.l.as_mut_ptr() as usize;
        self.lmask = mask;
        Ok(())
    }

    /// 링의 가장 오래된 칸(S)을 M8[rS]에 쓰고 rS를 8 늘린다
    fn stack_store<B: Bus>(&mut self, bus: &mut B, loc: u64) -> Result<(), Stop> {
        let addr = self.g[RS];
        let k = (self.s & self.lmask) as usize;
        self.code_store(addr);
        bus.store(Size::Octa.align(addr), Size::Octa, self.l[k]).map_err(|_| mem_fault(loc, addr))?;
        self.g[RS] = addr.wrapping_add(8);
        self.s = self.s.wrapping_add(1);
        Ok(())
    }

    /// `stack_store`의 반대: rS를 8 줄이고 M8[rS]를 링 칸 S에 읽는다
    fn stack_load<B: Bus>(&mut self, bus: &mut B, loc: u64) -> Result<(), Stop> {
        self.s = self.s.wrapping_sub(1);
        let addr = self.g[RS].wrapping_sub(8);
        self.g[RS] = addr;
        let k = (self.s & self.lmask) as usize;
        self.l[k] = bus.load(Size::Octa.align(addr), Size::Octa).map_err(|_| mem_fault(loc, addr))?;
        Ok(())
    }

    /// 명령을 최대 `budget`개 실행하고 실행한 수를 돌려준다. 버스가 확인을 요청하면(`Bus::pending`) 그 명령 뒤에 돌아온다.
    /// 호출 한 번에 여러 명령을 돌아 명령마다 드는 함수 진입·복귀를 없앤다
    /// 번역한 블록이 있으면 블록 단위로 실행한다(jit.rs)
    pub fn run<B: Bus>(&mut self, bus: &mut B, budget: u64) -> (u64, Result<(), Stop>) {
        let use_jit = self.jit.is_some() && self.jit_enter(bus);
        let mut n = 0;
        while n < budget {
            if use_jit && !self.attention && !self.ru_exact {
                if let Some((k, result)) = self.jit_block(bus, budget - n) {
                    n += k;
                    if result.is_err() {
                        return (n, result);
                    }
                    if bus.pending() {
                        break;
                    }
                    continue;
                }
            }
            n += 1;
            if let Err(e) = self.step_inline(bus) {
                return (n, Err(e));
            }
            if bus.pending() {
                break;
            }
        }
        (n, Ok(()))
    }

    /// 번역 코드가 읽을 RAM·코드 표 위치를 정한다. 버스가 RAM을 내주지 않으면 번역을 쓰지 않는다
    fn jit_enter<B: Bus>(&mut self, bus: &mut B) -> bool {
        let Some(view) = bus.ram_view() else { return false };
        self.jit_chunks = view.chunks;
        self.jit_ram_size = view.size;
        self.jit_boot = view.boot;
        self.jit_code_bits = self.icache.code_bits();
        self.jit_link = 0;
        true
    }

    /// PC의 블록을 실행한다. 블록이 없거나(아직 덜 실행됐거나 번역할 수 없음) 지금 돌릴 수 없으면 None(해석기가 한 명령)
    #[inline]
    fn jit_block<B: Bus>(&mut self, bus: &mut B, room: u64) -> Option<(u64, Result<(), Stop>)> {
        if self.icache.check_generation(bus.code_generation()) {
            self.jit.as_mut()?.flush();
        }
        if self.jit.as_ref()?.has_pending() {
            self.jit.as_mut()?.poll();
        }
        let pc = self.pc;
        let lg = jit::lg_key(self.big_l, self.big_g);
        let link = std::mem::take(&mut self.jit_link);
        let (f, len) = match self.jit.as_mut()?.lookup(pc, lg) {
            jit::Lookup::Run(f, len) => (f, len),
            jit::Lookup::Interpret => return None,
            jit::Lookup::Compile => {
                self.jit_request(bus);
                return None;
            }
        };
        let len = len as u64;
        // 명령 수 한도 안에서 끝나야 하고, rI가 블록 안에서 0이 되면 그 명령에서 정확히 세워야 한다
        let to_interval = self.ri_hit.wrapping_sub(self.icount);
        if len > room || (1..=len).contains(&to_interval) {
            return None;
        }
        // 직전 블록이 비어 있는 출구 칸으로 나와 바로 이 블록에 왔다(해석기를 거치지 않았다)
        if link != 0 {
            self.jit.as_mut()?.link(link - 1, pc, lg);
        }
        // 이어 가는 블록도 끝나서 한도와 rI 기한(ri_hit의 바로 앞 명령까지)을 넘지 않도록
        let mut end = self.icount.wrapping_add(room);
        if to_interval != 0 && to_interval <= room {
            end = self.icount.wrapping_add(to_interval - 1);
        }
        self.jit_limit = end.saturating_sub(jit::MAX_LEN as u64);
        let before = self.icount;
        self.jit_status = 0;
        let entry: jit::EntryFn = unsafe { std::mem::transmute(self.jit.as_ref()?.entry) };
        let status = unsafe { entry(f, self as *mut Cpu as *mut u8, bus as *mut B as *mut u8) };
        let k = self.icount.wrapping_sub(before);
        if status == jit::STATUS_OK {
            Some((k, Ok(())))
        } else {
            Some((k, Err(self.jit_stop.take().unwrap_or(Stop::Halt))))
        }
    }

    /// 블록 끝에서 해석기가 실행한 명령 뒤에 바로 이어 갈 블록(jit.rs h_next). 디스패처의 확인을 여기서 한다:
    /// rQ·rK·RESUME 확인이 필요 없고, 버스가 확인을 요청하지 않았고, 코드 세대가 그대로이고, 명령 수가 jit_limit 안이다
    fn jit_next<B: Bus>(&mut self, bus: &mut B) -> usize {
        if self.attention
            || self.ru_exact
            || bus.pending()
            || !self.icache.same_generation(bus.code_generation())
            || self.icount > self.jit_limit
        {
            return 0;
        }
        let lg = jit::lg_key(self.big_l, self.big_g);
        self.jit.as_ref().map_or(0, |j| j.probe(self.pc, lg))
    }

    /// PC부터 블록을 모아 번역을 요청한다(번역 스레드가 하고, 그동안은 해석기로 실행한다)
    #[cold]
    fn jit_request<B: Bus>(&mut self, bus: &mut B) {
        let mut insts = Vec::with_capacity(jit::MAX_LEN);
        let mut loc = self.pc;
        loop {
            let Ok(inst) = self.fetch(bus, loc) else { break };
            insts.push((loc, inst));
            loc = loc.wrapping_add(4);
            if jit::ends_block(inst) || insts.len() >= jit::MAX_LEN || loc & 0xfff == 0 {
                break;
            }
        }
        if insts.is_empty() {
            return;
        }
        let (big_l, big_g) = (self.big_l, self.big_g);
        if let Some(j) = &mut self.jit {
            j.request::<B>(insts, big_l, big_g);
        }
    }

    /// 블록 끝에서 해석기가 명령 하나를 실행한다(`step`과 같고, 동적 trap·RESUME 확인은 `run`이 블록 밖에서 한다)
    fn exec_one<B: Bus>(&mut self, bus: &mut B, loc: u64, inst: u32) -> Result<(), Stop> {
        self.pc = loc.wrapping_add(4);
        #[cfg(feature = "stats")]
        {
            self.opcodes[(inst >> 24) as usize] += 1;
        }
        if self.fast(bus, loc, inst)? {
            return Ok(());
        }
        self.general(bus, loc, inst, None)
    }

    #[cold]
    fn flush_jit(&mut self) {
        if let Some(j) = &mut self.jit {
            j.flush();
        }
    }

    /// CPU가 addr에 쓴다: 그 페이지에 읽어 둔 명령이 있었으면 그 페이지의 명령과 번역한 블록을 버리고 참
    #[inline]
    fn code_store(&mut self, addr: u64) -> bool {
        if !self.icache.store(addr) {
            return false;
        }
        if let Some(j) = &mut self.jit {
            j.invalidate_page(addr >> 12);
        }
        true
    }

    /// 명령 하나를 실행한다. rQ∧rK가 0이 아니면 명령 대신 동적 trap으로 rTT에 간다
    pub fn step<B: Bus>(&mut self, bus: &mut B) -> Result<(), Stop> {
        self.step_inline(bus)
    }

    /// `step`의 본체. 자주 쓰는 명령(`fast`)은 여기서 끝나고, 나머지는 따로 둔 `slow`로 간다
    #[inline(always)]
    fn step_inline<B: Bus>(&mut self, bus: &mut B) -> Result<(), Stop> {
        if self.attention {
            return self.slow(bus);
        }
        let loc = self.pc;
        let inst = self.fetch(bus, loc)?;
        self.pc = loc.wrapping_add(4);
        #[cfg(feature = "stats")]
        {
            self.opcodes[(inst >> 24) as usize] += 1;
        }
        if self.fast(bus, loc, inst)? {
            return Ok(());
        }
        self.general(bus, loc, inst, None)
    }

    /// `loc`의 명령어. 읽어 둔 것이 없으면 버스에서 읽어 둔다
    #[inline(always)]
    fn fetch<B: Bus>(&mut self, bus: &mut B, loc: u64) -> Result<u32, Stop> {
        if self.icache.check_generation(bus.code_generation()) {
            self.flush_jit();
        }
        match self.icache.get(loc) {
            (Some(inst), _) => Ok(inst),
            (None, slot) => {
                let inst = bus.fetch(loc & !3).map_err(|_| Stop::Fault(Fault::Fetch { loc }))?;
                self.icache.put(loc, slot, inst);
                Ok(inst)
            }
        }
    }

    /// 동적 trap·RESUME 끼워 넣기를 확인해야 할 때의 명령 하나
    #[inline(never)]
    fn slow<B: Bus>(&mut self, bus: &mut B) -> Result<(), Stop> {
        // RESUME이 끼워 넣은 명령은 rW-4에 있던 것처럼 실행하고, 다음 명령은 rW에서 읽는다
        let resume = if self.attention {
            if self.resume.is_none() && self.g[RQ] & self.g[RK] != 0 {
                self.trap(self.g[RTT], SIGN, 0, 0);
                self.attention = false;
                return Ok(());
            }
            let r = self.resume.take();
            // 끼워 넣은 명령 다음 step에서도 동적 trap을 확인한다
            self.attention = self.g[RQ] & self.g[RK] != 0;
            r
        } else {
            None
        };
        let (loc, inst) = match resume {
            Some(r) => (self.pc.wrapping_sub(4), r.inst),
            None => {
                let loc = self.pc;
                let inst = self.fetch(bus, loc)?;
                self.pc = loc.wrapping_add(4);
                (loc, inst)
            }
        };
        #[cfg(feature = "stats")]
        {
            self.opcodes[(inst >> 24) as usize] += 1;
        }
        if resume.is_none() && self.fast(bus, loc, inst)? {
            return Ok(());
        }
        self.general(bus, loc, inst, resume)
    }

    /// 해석 틀(`Ctx`, 플래그 표)로 명령 하나를 실행한다. `resume`은 RESUME이 끼워 넣은 명령의 정보
    #[inline(never)]
    fn general<B: Bus>(&mut self, bus: &mut B, loc: u64, inst: u32, resume: Option<Resume>) -> Result<(), Stop> {
        let mut op = (inst >> 24) as u8;
        if let Some(Resume { rop: RESUME_SET, .. }) = resume {
            op = ORI;
        }
        let mut c = Ctx {
            loc,
            inst,
            op,
            xx: ((inst >> 16) & 0xff) as usize,
            yy: ((inst >> 8) & 0xff) as usize,
            zz: (inst & 0xff) as usize,
            yz: (inst & 0xffff) as u64,
            x: 0,
            y: 0,
            z: 0,
            a: 0,
            b: 0,
            w: 0,
            exc: 0,
            dest: None,
        };
        let info = &INFO[op as usize];
        let f = info.flags;
        if f & REL_ADDR != 0 {
            // 상대 주소: 앞쪽은 YZ(JMP는 XYZ)를 그대로, 뒤쪽(홀수 opcode)은 2^16(2^24)을 뺀다
            let mut yz = if op & 0xfe == JMP { (inst & 0xff_ffff) as i64 } else { (inst & 0xffff) as i64 };
            if op & 1 != 0 {
                yz -= if op == JMPB { 0x100_0000 } else { 0x1_0000 };
            }
            c.y = self.pc;
            c.z = loc.wrapping_add((yz << 2) as u64);
        }
        self.install_operands(&mut c, info);
        match resume {
            // ropcode 2: $X ← rZ (ORI $X,rZ,0), rX 셋째 바이트의 예외를 함께 일으킨다
            Some(r) if r.rop == RESUME_SET => {
                c.y = r.z;
                c.z = 0;
                c.exc = r.exc;
            }
            // ropcode 1: 두 피연산자 대신 rY·rZ
            Some(r) if r.rop == RESUME_CONT => {
                c.y = r.y;
                c.z = r.z;
            }
            _ => {}
        }
        if f & X_DEST != 0 {
            c.dest = Some(self.install_dest(c.xx, bus, loc)?);
        }
        c.w = c.y.wrapping_add(c.z);
        self.execute(&mut c, bus)
    }

    /// TRAP·동적 trap 공통: rWW·rXX·rYY·rZZ·rBB를 채우고 $255←rJ, rK←0, PC←target
    fn trap(&mut self, target: u64, xx: u64, yy: u64, zz: u64) {
        self.g[RWW] = self.pc;
        self.g[RXX] = xx;
        self.g[RYY] = yy;
        self.g[RZZ] = zz;
        self.g[RBB] = self.g[255];
        self.g[255] = self.g[RJ];
        self.g[RK] = 0;
        self.pc = target;
    }

    fn install_operands(&mut self, c: &mut Ctx, info: &OpInfo) {
        let f = info.flags;
        if f & X_SOURCE != 0 {
            c.b = self.reg(c.xx);
        }
        if info.third != NO_THIRD {
            c.b = self.g[info.third as usize];
        }
        if f & Z_IMMED != 0 {
            c.z = c.zz as u64;
        } else if f & Z_SOURCE != 0 {
            c.z = self.reg(c.zz);
        } else if c.op & 0xf0 == SETH {
            // SET·INC·OR·ANDN 와이드 즉치: z는 YZ를 자리에 맞춰 민 값, y는 $X
            c.z = c.yz << (48 - 16 * (c.op & 3) as u32);
            c.y = c.b;
        }
        if f & Y_IMMED != 0 {
            c.y = c.yy as u64;
        } else if f & Y_SOURCE != 0 {
            c.y = self.reg(c.yy);
        }
    }

    /// $X를 결과 레지스터로 정한다. X가 rL 이상인 로컬이면 rL을 늘린다.
    #[inline(always)]
    fn install_dest<B: Bus>(&mut self, xx: usize, bus: &mut B, loc: u64) -> Result<Dest, Stop> {
        if xx as u32 >= self.big_g {
            return Ok(Dest::Global(xx));
        }
        while xx as u32 >= self.big_l {
            self.increase_l(bus, loc)?;
        }
        Ok(Dest::Local(self.ring(xx as u32)))
    }

    fn store_x(&mut self, c: &Ctx) {
        if let Some(d) = c.dest {
            self.write(d, c.x);
        }
    }

    fn execute<B: Bus>(&mut self, c: &mut Ctx, bus: &mut B) -> Result<(), Stop> {
        let (y, z, b) = (c.y, c.z, c.b);
        match c.op {
            // 덧셈·뺄셈. 부호가 같은 두 수를 더해 부호가 바뀌면 오버플로
            ADD | ADDI => {
                c.x = c.w;
                if (y ^ z) & SIGN == 0 && (y ^ c.x) & SIGN != 0 {
                    c.exc |= exc::V;
                }
            }
            SUB | SUBI | NEG | NEGI => {
                c.x = y.wrapping_sub(z);
                if (c.x ^ z) & SIGN == 0 && (c.x ^ y) & SIGN != 0 {
                    c.exc |= exc::V;
                }
            }
            ADDU | ADDUI | INCH | INCMH | INCML | INCL => c.x = c.w,
            SUBU | SUBUI | NEGU | NEGUI => c.x = y.wrapping_sub(z),
            IIADDU..=XVIADDUI => c.x = (y << (((c.op & 0xf) >> 1) - 3)).wrapping_add(z),
            SETH | SETMH | SETML | SETL => c.x = z,

            // 비트 논리
            OR | ORI | ORH | ORMH | ORML | ORL => c.x = y | z,
            ORN | ORNI => c.x = y | !z,
            NOR | NORI => c.x = !(y | z),
            XOR | XORI => c.x = y ^ z,
            AND | ANDI => c.x = y & z,
            ANDN | ANDNI | ANDNH | ANDNMH | ANDNML | ANDNL => c.x = y & !z,
            NAND | NANDI => c.x = !(y & z),
            NXOR | NXORI => c.x = !(y ^ z),

            // 시프트
            SL | SLI => {
                let (x, v) = int::shift_left_signed(y, z);
                c.x = x;
                if v {
                    c.exc |= exc::V;
                }
            }
            SLU | SLUI => c.x = int::shift_left(y, z),
            SR | SRI => c.x = int::shift_right(y, z, false),
            SRU | SRUI => c.x = int::shift_right(y, z, true),

            // 비트 선택·개수·행렬, 바이트 단위(벡터) 포화 뺄셈
            MUX | MUXI => c.x = (y & b) | (z & !b),
            SADD | SADDI => c.x = (y & !z).count_ones() as u64,
            MOR | MORI => c.x = int::bool_mult(y, z, false),
            MXOR | MXORI => c.x = int::bool_mult(y, z, true),
            BDIF | BDIFI => c.x = int::byte_diff(y, z),
            WDIF | WDIFI => c.x = int::wyde_diff(y, z),
            TDIF | TDIFI => c.x = int::tetra_diff(y, z),
            ODIF | ODIFI => c.x = int::octa_diff(y, z),

            // 곱셈·나눗셈
            MUL | MULI => {
                let (x, v) = int::mul_signed(y, z);
                c.x = x;
                if v {
                    c.exc |= exc::V;
                }
            }
            MULU | MULUI => {
                let (x, hi) = int::mul_unsigned(y, z);
                c.x = x;
                c.a = hi;
                self.g[RH] = hi;
            }
            DIV | DIVI => {
                if z == 0 {
                    // 0으로 나누면 몫 0, 나머지는 피제수
                    c.a = y;
                    c.exc |= exc::D;
                } else {
                    let (q, r, v) = int::div_signed(y, z);
                    c.x = q;
                    c.a = r;
                    if v {
                        c.exc |= exc::V;
                    }
                }
                self.g[RR] = c.a;
            }
            DIVU | DIVUI => {
                let (q, r) = int::div_unsigned(b, y, z);
                c.x = q;
                c.a = r;
                self.g[RR] = r;
            }

            // 비교
            CMP | CMPI => c.x = ((y as i64 > z as i64) as i64 - ((y as i64) < z as i64) as i64) as u64,
            CMPU | CMPUI => c.x = ((y > z) as i64 - (y < z) as i64) as u64,

            // 조건부 설정: 조건이 맞으면 z, 아니면 $X(CS) 또는 0(ZS)
            CSN..=ZSEVI => c.x = if int::register_truth(y, c.op) { z } else { b },

            // 분기(B·PB는 예측 힌트만 다르다), 점프, 주소
            BN..=PBEVB => {
                if int::register_truth(b, c.op) {
                    self.pc = z;
                }
            }
            JMP | JMPB => self.pc = z,
            GO | GOI => {
                c.x = self.pc;
                self.pc = c.w;
            }
            GETA | GETAB => c.x = z,
            SWYM => {}
            SYNC => {
                if c.xx != 0 || c.yy != 0 || c.zz > 7 {
                    return Err(illegal(c));
                }
            }

            // 캐시 관리: 범위 [w, w+X]를 버스에 알린다
            PRELD | PRELDI | PREGO | PREGOI | PREST | PRESTI | SYNCD | SYNCDI | SYNCID | SYNCIDI => {
                let op = match c.op {
                    PRELD | PRELDI => CacheOp::PreloadData,
                    PREGO | PREGOI => CacheOp::PreloadInstruction,
                    PREST | PRESTI => CacheOp::PrestoreData,
                    SYNCD | SYNCDI => CacheOp::SyncData,
                    _ => CacheOp::SyncInstruction,
                };
                c.x = c.w.wrapping_add(c.xx as u64);
                bus.cache_op(op, c.w, c.xx as u64 + 1);
            }

            // 읽기: 주소를 크기에 맞춰 정렬하고, U가 없는 opcode는 부호 확장한다
            LDB..=LDTUI => {
                let size = [Size::Byte, Size::Wyde, Size::Tetra][((c.op >> 2) & 3) as usize];
                let v = load(bus, c, size)?;
                let bits = 64 - 8 * size.bytes() as u32;
                c.x = if c.op & 2 == 0 { (((v << bits) as i64) >> bits) as u64 } else { v };
            }
            LDO | LDOI | LDOU | LDOUI | LDUNC | LDUNCI => c.x = load(bus, c, Size::Octa)?,
            LDHT | LDHTI => c.x = load(bus, c, Size::Tetra)? << 32,

            // 쓰기: U가 없는 opcode는 값이 그 크기의 부호 있는 범위를 넘으면 V
            STB..=STTUI => {
                let size = [Size::Byte, Size::Wyde, Size::Tetra][((c.op >> 2) & 3) as usize];
                let bits = 64 - 8 * size.bytes() as u32;
                if c.op & 2 == 0 && (((b << bits) as i64) >> bits) as u64 != b {
                    c.exc |= exc::V;
                }
                self.store_mem(bus, c, size, b)?;
            }
            STO | STOI | STOU | STOUI | STUNC | STUNCI => self.store_mem(bus, c, Size::Octa, b)?,
            STHT | STHTI => self.store_mem(bus, c, Size::Tetra, b >> 32)?,
            STCO | STCOI => self.store_mem(bus, c, Size::Octa, c.xx as u64)?,

            // CSWAP: M8[w]가 rP와 같으면 $X를 쓰고 1, 다르면 rP에 M8[w]를 읽고 0
            CSWAP | CSWAPI => {
                let m = load(bus, c, Size::Octa)?;
                if m == self.g[RP] {
                    self.store_mem(bus, c, Size::Octa, b)?;
                    c.x = 1;
                } else {
                    self.g[RP] = m;
                    c.x = 0;
                }
            }

            // 부동소수점: 사칙연산·나머지는 rA의 반올림 모드
            FADD | FSUB | FMUL | FDIV | FREM => {
                let r = Round::from_ra(self.g[RA]);
                let (x, e) = match c.op {
                    FADD => float::fadd(y, z, r),
                    FSUB => float::fsub(y, z, r),
                    FMUL => float::fmul(y, z, r),
                    FDIV => float::fdiv(y, z, r),
                    _ => float::frem(y, z),
                };
                c.x = x;
                c.exc |= e;
            }
            // 단항 연산: Y 필드(0~4)가 반올림 모드, 0이면 rA
            FSQRT | FINT | FIX | FIXU | FLOT..=SFLOTUI => {
                if y > 4 {
                    return Err(illegal(c));
                }
                let r = Round::from_field(y).unwrap_or_else(|| Round::from_ra(self.g[RA]));
                let (x, e) = match c.op {
                    FSQRT => float::fsqrt(z, r),
                    FINT => float::fint(z, r),
                    FIX => float::fix(z, r, false),
                    FIXU => float::fix(z, r, true),
                    _ => float::flot(z, r, c.op & 2 != 0, c.op & 4 != 0),
                };
                c.x = x;
                c.exc |= e;
            }
            FCMP => {
                c.x = match float::fcomp(y, z) {
                    -1 => u64::MAX,
                    1 => 1,
                    2 => {
                        c.exc |= exc::I;
                        0
                    }
                    _ => 0,
                };
            }
            FUN => c.x = (float::fcomp(y, z) == 2) as u64,
            FEQL => c.x = (float::fcomp(y, z) == 0) as u64,
            // ε 비교: b = rE
            FCMPE => {
                c.x = match float::feps(y, z, b, true) {
                    1 => 0,
                    2 => {
                        c.exc |= exc::I;
                        0
                    }
                    _ => match float::fcomp(y, z) {
                        -1 => u64::MAX,
                        1 => 1,
                        2 => {
                            c.exc |= exc::I;
                            0
                        }
                        _ => 0,
                    },
                };
            }
            FEQLE => {
                c.x = match float::feps(y, z, b, false) {
                    1 => 1,
                    2 => {
                        c.exc |= exc::I;
                        0
                    }
                    _ => 0,
                };
            }
            FUNE => c.x = (float::feps(y, z, b, true) == 2) as u64,
            LDSF | LDSFI => c.x = float::load_sf(load(bus, c, Size::Tetra)? as u32),
            STSF | STSFI => {
                let (t, e) = float::store_sf(b, Round::from_ra(self.g[RA]));
                c.exc |= e;
                self.store_mem(bus, c, Size::Tetra, t as u64)?;
            }

            // 레지스터 스택
            PUSHGO | PUSHGOI => {
                self.pc = c.w;
                self.push(c.xx, c.loc, bus)?;
                c.dest = None;
            }
            PUSHJ | PUSHJB => {
                self.pc = z;
                self.push(c.xx, c.loc, bus)?;
                c.dest = None;
            }
            POP => self.pop(c.xx, c.yz, c.loc, bus)?,
            SAVE => {
                if (c.xx as u32) < self.big_g || c.yy != 0 || c.zz != 0 {
                    return Err(illegal(c));
                }
                self.save(c, bus)?;
            }
            UNSAVE => {
                if c.xx != 0 || c.yy != 0 {
                    return Err(illegal(c));
                }
                self.unsave(c, bus)?;
            }

            // 인터럽트
            TRIP => c.exc |= exc::H,
            TRAP => {
                if c.inst == 0 && self.config.halt_on_trap0 {
                    self.pc = c.loc;
                    return Err(Stop::Halt);
                }
                self.trap(self.g[RT], SIGN | c.inst as u64, y, z);
            }
            RESUME => self.resume(c)?,

            // 특수 레지스터
            GET => {
                if c.yy != 0 || c.zz >= 32 {
                    return Err(illegal(c));
                }
                c.x = self.special(c.zz);
                if c.zz == RQ {
                    self.rq_seen = c.x;
                }
            }
            PUT | PUTI => self.put(c)?,

            _ => return Err(illegal(c)),
        }
        self.store_x(c);
        if c.exc != 0 {
            self.finish(c);
        }
        self.count(c.loc, c.op);
        Ok(())
    }

    /// 자주 쓰는 명령을 해석 틀(`Ctx`, 플래그 표) 없이 실행한다. 처리했으면 true, 아니면 일반 경로로 간다.
    /// 산술 예외를 낼 수 있는 명령(ADD·SUB·SL·부호 있는 store 등)과 레지스터 스택 명령은 일반 경로가 맡는다.
    /// 레지스터를 읽은 뒤 결과 레지스터를 정하는 순서는 일반 경로(install_operands → install_dest)와 같다
    #[inline(always)]
    fn fast<B: Bus>(&mut self, bus: &mut B, loc: u64, inst: u32) -> Result<bool, Stop> {
        let op = (inst >> 24) as u8;
        let xx = ((inst >> 16) & 0xff) as usize;
        let yy = ((inst >> 8) & 0xff) as usize;
        let zz = (inst & 0xff) as usize;
        // 짝수 opcode는 $Z, 홀수 opcode는 즉치값 Z
        let z = |cpu: &Self| if op & 1 != 0 { zz as u64 } else { cpu.reg(zz) };
        let x = match op {
            ADDU | ADDUI => self.reg(yy).wrapping_add(z(self)),
            SUBU | SUBUI => self.reg(yy).wrapping_sub(z(self)),
            IIADDU..=XVIADDUI => (self.reg(yy) << (((op & 0xf) >> 1) - 3)).wrapping_add(z(self)),
            NEGU | NEGUI => (yy as u64).wrapping_sub(z(self)),
            OR | ORI => self.reg(yy) | z(self),
            AND | ANDI => self.reg(yy) & z(self),
            XOR | XORI => self.reg(yy) ^ z(self),
            ANDN | ANDNI => self.reg(yy) & !z(self),
            SLU | SLUI => int::shift_left(self.reg(yy), z(self)),
            SR | SRI => int::shift_right(self.reg(yy), z(self), false),
            SRU | SRUI => int::shift_right(self.reg(yy), z(self), true),
            CMP | CMPI => {
                let (y, z) = (self.reg(yy) as i64, z(self) as i64);
                ((y > z) as i64 - (y < z) as i64) as u64
            }
            CMPU | CMPUI => {
                let (y, z) = (self.reg(yy), z(self));
                ((y > z) as i64 - (y < z) as i64) as u64
            }
            // CS는 조건이 아니면 $X, ZS는 0
            CSN..=ZSEVI => {
                let b = if op < ZSN { self.reg(xx) } else { 0 };
                let z = z(self);
                if int::register_truth(self.reg(yy), op) { z } else { b }
            }
            DIVU | DIVUI => {
                let (q, r) = int::div_unsigned(self.g[RD], self.reg(yy), z(self));
                self.g[RR] = r;
                q
            }
            // 와이드 즉치: SET·INC·OR·ANDN의 H·MH·ML·L
            SETH..=ANDNL => {
                let w = ((inst & 0xffff) as u64) << (48 - 16 * (op & 3) as u32);
                match op & 0xfc {
                    SETH => w,
                    INCH => self.reg(xx).wrapping_add(w),
                    ORH => self.reg(xx) | w,
                    _ => self.reg(xx) & !w,
                }
            }
            // 읽기: 주소를 크기에 맞춰 정렬하고, U가 없는 opcode는 부호 확장한다
            LDB..=LDOUI => {
                let w = self.reg(yy).wrapping_add(z(self));
                let size = [Size::Byte, Size::Wyde, Size::Tetra, Size::Octa][((op >> 2) & 3) as usize];
                let dest = self.install_dest(xx, bus, loc)?;
                let v = bus.load(size.align(w), size).map_err(|_| mem_fault(loc, w))?;
                let bits = 64 - 8 * size.bytes() as u32;
                let v = if op & 2 == 0 && bits != 0 { (((v << bits) as i64) >> bits) as u64 } else { v };
                self.write(dest, v);
                self.count(loc, op);
                return Ok(true);
            }
            // 쓰기: 값의 범위 검사가 없는 STBU·STWU·STTU·STO·STOU
            STBU | STBUI | STWU | STWUI | STTU | STTUI | STO | STOI | STOU | STOUI => {
                let w = self.reg(yy).wrapping_add(z(self));
                let size = [Size::Byte, Size::Wyde, Size::Tetra, Size::Octa][((op >> 2) & 3) as usize];
                let addr = size.align(w);
                self.code_store(addr);
                bus.store(addr, size, self.reg(xx)).map_err(|_| mem_fault(loc, w))?;
                self.count(loc, op);
                return Ok(true);
            }
            // 분기: 앞쪽은 YZ, 뒤쪽(홀수 opcode)은 YZ - 2^16
            BN..=PBEVB => {
                if int::register_truth(self.reg(xx), op) {
                    let yz = (inst & 0xffff) as i64 - if op & 1 != 0 { 0x1_0000 } else { 0 };
                    self.pc = loc.wrapping_add((yz << 2) as u64);
                }
                self.count(loc, op);
                return Ok(true);
            }
            JMP | JMPB => {
                let xyz = (inst & 0xff_ffff) as i64 - if op & 1 != 0 { 0x100_0000 } else { 0 };
                self.pc = loc.wrapping_add((xyz << 2) as u64);
                self.count(loc, op);
                return Ok(true);
            }
            // GET: rQ는 마지막 GET 값을 기억해야 하므로 일반 경로
            GET if yy == 0 && zz < 32 && zz != RQ => self.special(zz),
            // PUT rJ(PUSHJ·POP 앞뒤에 자주 나온다). 그 밖의 특수 레지스터는 제약과 부수 효과가 있어 일반 경로
            PUT | PUTI if xx == RJ && yy == 0 => {
                self.g[RJ] = z(self);
                self.count(loc, op);
                return Ok(true);
            }
            // PUSHJ·PUSHGO: 형식에 X_DEST가 있어 일반 경로처럼 $X를 결과 레지스터로 정한 뒤 레지스터 스택을 민다
            PUSHJ | PUSHJB | PUSHGO | PUSHGOI => {
                let target = if op & 0xfe == PUSHJ {
                    let yz = (inst & 0xffff) as i64 - if op & 1 != 0 { 0x1_0000 } else { 0 };
                    loc.wrapping_add((yz << 2) as u64)
                } else {
                    self.reg(yy).wrapping_add(z(self))
                };
                self.install_dest(xx, bus, loc)?;
                self.pc = target;
                self.push(xx, loc, bus)?;
                self.count(loc, op);
                return Ok(true);
            }
            POP => {
                self.pop(xx, (inst & 0xffff) as u64, loc, bus)?;
                self.count(loc, op);
                return Ok(true);
            }
            GETA | GETAB => {
                let yz = (inst & 0xffff) as i64 - if op & 1 != 0 { 0x1_0000 } else { 0 };
                loc.wrapping_add((yz << 2) as u64)
            }
            // GO: $X ← 다음 명령 주소, PC ← $Y + Z
            GO | GOI => {
                let target = self.reg(yy).wrapping_add(z(self));
                let dest = self.install_dest(xx, bus, loc)?;
                self.write(dest, self.pc);
                self.pc = target;
                self.count(loc, op);
                return Ok(true);
            }
            // STCO: 옥타에 상수 X를 쓴다
            STCO | STCOI => {
                let w = self.reg(yy).wrapping_add(z(self));
                let addr = Size::Octa.align(w);
                self.code_store(addr);
                bus.store(addr, Size::Octa, xx as u64).map_err(|_| mem_fault(loc, w))?;
                self.count(loc, op);
                return Ok(true);
            }
            _ => return Ok(false),
        };
        let dest = self.install_dest(xx, bus, loc)?;
        self.write(dest, x);
        self.count(loc, op);
        Ok(true)
    }

    /// 명령의 주소 w에 `value`의 하위 `size` 바이트를 쓴다. 그 페이지에 읽어 둔 명령이 있으면 버린다
    #[inline]
    fn store_mem<B: Bus>(&mut self, bus: &mut B, c: &Ctx, size: Size, value: u64) -> Result<(), Stop> {
        let addr = size.align(c.w);
        self.code_store(addr);
        bus.store(addr, size, value).map_err(|_| mem_fault(c.loc, c.w))
    }

    /// PUSHJ·PUSHGO: $X(전역이면 rL 자리)를 구멍으로 남기고 그 아래 로컬을 감춘다. rJ = 다음 명령 주소
    /// `xx`는 명령의 X, `loc`은 명령 주소다. 형식의 X_DEST에 따른 `install_dest`는 부르는 쪽이 먼저 한다
    #[inline(always)]
    fn push<B: Bus>(&mut self, xx: usize, loc: u64, bus: &mut B) -> Result<(), Stop> {
        let mut xx = xx as u32;
        if xx >= self.big_g {
            xx = self.big_l;
            self.big_l += 1;
            self.make_room(bus, loc)?;
        }
        // 구멍에 감춘 레지스터 수를 적는다
        let k = self.ring(xx);
        self.l[k] = xx as u64;
        self.g[RJ] = loc.wrapping_add(4);
        self.big_l -= xx + 1;
        self.o = self.o.wrapping_add(xx + 1);
        self.g[RO] = self.g[RO].wrapping_add(((xx + 1) as u64) << 3);
        self.g[RL] = self.big_l as u64;
        Ok(())
    }

    /// POP X,YZ: 결과 X개를 남기고 감췄던 로컬을 되살린 뒤 rJ + 4·YZ로 간다. `loc`은 명령 주소
    #[inline]
    fn pop<B: Bus>(&mut self, xx: usize, yz: u64, loc: u64, bus: &mut B) -> Result<(), Stop> {
        let xx = xx as u32;
        let mut y = 0;
        if xx != 0 && xx <= self.big_l {
            y = self.l[self.ring(xx - 1)];
        }
        if self.g[RS] == self.g[RO] {
            self.stack_load(bus, loc)?;
        }
        let k = (self.l[self.ring(self.lmask)] & 0xff) as u32; // 칸 O-1: 구멍
        while self.o.wrapping_sub(self.s) <= k {
            self.stack_load(bus, loc)?;
        }
        self.big_l = (k + if xx <= self.big_l { xx } else { self.big_l + 1 }).min(self.big_g);
        if self.big_l > k {
            let hole = self.ring(self.lmask);
            self.l[hole] = y;
        }
        self.pc = self.g[RJ].wrapping_add(yz << 2);
        self.o = self.o.wrapping_sub(k + 1);
        self.g[RO] = self.g[RO].wrapping_sub(((k + 1) as u64) << 3);
        self.g[RL] = self.big_l as u64;
        Ok(())
    }

    /// SAVE $X,0: 로컬 전부와 전역·특수 레지스터를 레지스터 스택에 쌓고 $X = 마지막 칸 주소
    fn save<B: Bus>(&mut self, c: &mut Ctx, bus: &mut B) -> Result<(), Stop> {
        let k = self.ring(self.big_l);
        self.l[k] = self.big_l as u64;
        self.big_l += 1;
        if self.s.wrapping_sub(self.o).wrapping_sub(self.big_l) & self.lmask == 0 {
            self.stack_store(bus, c.loc)?;
        }
        self.o = self.o.wrapping_add(self.big_l);
        self.g[RO] = self.g[RO].wrapping_add((self.big_l as u64) << 3);
        self.big_l = 0;
        self.g[RL] = 0;
        while self.g[RO] != self.g[RS] {
            self.stack_store(bus, c.loc)?;
        }
        // 순서: $G..$255, rB, rD, rE, rH, rJ, rM, rR, rP, rW, rX, rY, rZ, (rG,rA)
        let mut k = self.big_g as usize;
        loop {
            let v = if k == RZ + 1 { ((self.big_g as u64) << 56) | (self.g[RA] & 0xffff_ffff) } else { self.g[k] };
            let addr = self.g[RS];
            self.code_store(addr);
            bus.store(Size::Octa.align(addr), Size::Octa, v).map_err(|_| mem_fault(c.loc, addr))?;
            self.s = self.s.wrapping_add(1);
            self.g[RS] = addr.wrapping_add(8);
            k = match k {
                255 => RB,
                RR => RP,
                k if k == RZ + 1 => break,
                k => k + 1,
            };
        }
        self.o = self.s;
        self.g[RO] = self.g[RS];
        c.x = self.g[RO].wrapping_sub(8);
        Ok(())
    }

    /// UNSAVE $Z: SAVE의 반대. $Z는 SAVE가 돌려준 주소
    fn unsave<B: Bus>(&mut self, c: &mut Ctx, bus: &mut B) -> Result<(), Stop> {
        self.g[RS] = (c.z & !7).wrapping_add(8);
        let mut k = RZ + 1;
        loop {
            let addr = self.g[RS].wrapping_sub(8);
            self.g[RS] = addr;
            let v = bus.load(Size::Octa.align(addr), Size::Octa).map_err(|_| mem_fault(c.loc, addr))?;
            if k == RZ + 1 {
                self.big_g = ((v >> 56) as u32).max(32);
                self.g[RG] = self.big_g as u64;
                self.g[RA] = v & 0x3ffff;
            } else {
                self.g[k] = v;
            }
            k = match k {
                RP => RR,
                RB => 255,
                k if k == self.big_g as usize => break,
                k => k - 1,
            };
        }
        self.s = (self.g[RS] >> 3) as u32;
        self.stack_load(bus, c.loc)?;
        let k = (self.l[(self.s & self.lmask) as usize] & 0xff) as u32;
        for _ in 0..k {
            self.stack_load(bus, c.loc)?;
        }
        self.o = self.s;
        self.g[RO] = self.g[RS];
        self.big_l = k.min(self.big_g);
        self.g[RL] = self.big_l as u64;
        self.g[RG] = self.big_g as u64;
        Ok(())
    }

    /// PUT X,$Z(또는 Z). rN·rO·rS는 바꿀 수 없고, rA·rL·rG는 값의 제약이 있다
    fn put(&mut self, c: &mut Ctx) -> Result<(), Stop> {
        let xx = c.xx;
        if c.yy != 0 || xx >= 32 || matches!(xx, RN | RO | RS) {
            return Err(illegal(c));
        }
        let mut z = c.z;
        match xx {
            RA if z >= 0x40000 => return Err(illegal(c)),
            // rL은 줄이기만 한다
            RL => {
                if z > self.big_l as u64 {
                    z = self.big_l as u64;
                } else {
                    self.big_l = z as u32;
                }
            }
            RG => {
                if z > 255 || z < self.big_l as u64 || z < 32 {
                    return Err(illegal(c));
                }
                for j in z as usize..self.big_g as usize {
                    self.g[j] = 0;
                }
                self.big_g = z as u32;
            }
            // 마지막 GET rQ 뒤 0에서 1이 된 비트는 남긴다
            RQ => z |= self.g[RQ] & !self.rq_seen,
            RC | RI | RU => {
                self.set_counter(xx, z);
                return Ok(());
            }
            _ => {}
        }
        self.g[xx] = z;
        if matches!(xx, RK | RQ) {
            self.attention = true;
        }
        Ok(())
    }

    /// RESUME 0: rW·rX·rY·rZ로, RESUME 1: rWW·rXX·rYY·rZZ로 돌아간다(그리고 rK←$255, $255←rBB).
    /// rX가 음수가 아니면 오른쪽 절반의 명령을 ropcode(왼쪽 바이트)에 따라 rW-4에 있던 것처럼 끼워 넣는다
    fn resume(&mut self, c: &Ctx) -> Result<(), Stop> {
        if c.xx != 0 || c.yy != 0 || c.zz > 1 {
            return Err(illegal(c));
        }
        let outer = c.zz == 1;
        let (w, x, y, z) = if outer { (RWW, RXX, RYY, RZZ) } else { (RW, RX, RY, RZ) };
        let (rw, rx) = (self.g[w], self.g[x]);
        let mut next = None;
        if rx & SIGN == 0 {
            let rop = (rx >> 56) as u8;
            let inst = rx as u32;
            let ok = match rop {
                // ropcode 1은 상위 니블이 0·1·2·3·6·7·C·D·E인 명령만
                RESUME_CONT => (1u32 << (inst >> 28)) & 0x8f30 == 0 && self.resume_dest_ok(inst),
                RESUME_SET => self.resume_dest_ok(inst),
                RESUME_AGAIN => (inst >> 24) as u8 != RESUME,
                RESUME_TRANS => outer && (inst >> 24) as u8 != RESUME,
                _ => false,
            };
            if !ok {
                return Err(illegal(c));
            }
            next = Some(Resume { rop, inst, y: self.g[y], z: self.g[z], exc: ((rx >> 32) & 0xff00) as u32 });
        }
        if outer {
            self.g[RK] = self.g[255];
            self.g[255] = self.g[RBB];
        }
        self.pc = rw;
        self.resume = next;
        self.attention = true;
        Ok(())
    }

    /// ropcode 1·2의 $X는 마진 레지스터면 안 된다
    fn resume_dest_ok(&self, inst: u32) -> bool {
        let k = (inst >> 16) & 0xff;
        !(k >= self.big_l && k < self.big_g)
    }

    /// 산술 예외가 난 명령을 마친 뒤: 예외를 rA 이벤트 비트에 남기거나 trip한다
    fn finish(&mut self, c: &mut Ctx) {
        // 정확한(X 없는) 언더플로는 U가 enable이 아니면 무시한다
        if c.exc & (exc::U | exc::X) == exc::U && self.g[RA] & exc::U as u64 == 0 {
            c.exc &= !exc::U;
        }
        if c.exc != 0 {
            // enable된 예외와 TRIP. 음수 주소의 명령은 trip하지 않는다
            let mut j = c.exc & (self.g[RA] as u32 | exc::H);
            if j != 0 && c.loc & SIGN == 0 {
                // 우선순위: H(주소 0), D(16), V(32), W, I, O, U, Z, X(128)
                let mut k = 0;
                while j & exc::H == 0 {
                    j <<= 1;
                    k += 1;
                }
                c.exc &= !(exc::H >> k);
                self.g[RW] = self.pc;
                self.pc = (k as u64) << 4;
                self.g[RX] = SIGN | c.inst as u64;
                let is_store = c.op & 0xe0 == STB;
                self.g[RY] = if is_store { c.w } else { c.y };
                self.g[RZ] = if is_store { c.b } else { c.z };
                self.g[RB] = self.g[255];
                self.g[255] = self.g[RJ];
            }
            self.g[RA] |= (c.exc >> 8) as u64 & 0xff;
        }
    }

    /// 명령 하나를 센다. rC는 1 늘고, rI는 1 줄어 0이 되면 rQ에 interval 비트를 세운다(`special`이 icount로 계산한다).
    /// rU는 OP∧(마스크) = 패턴인 명령을 센다(음수 주소의 명령은 카운트의 최상위 비트가 1일 때만)
    #[inline(always)]
    fn count(&mut self, loc: u64, op: u8) {
        self.icount = self.icount.wrapping_add(1);
        if self.icount == self.ri_hit {
            self.g[RQ] |= rq::INTERVAL;
            self.attention = true;
        }
        if self.ru_exact {
            let u = self.g[RU];
            let (pattern, mask) = ((u >> 56) as u8, (u >> 48) as u8);
            const COUNT: u64 = (1 << 48) - 1;
            const OS: u64 = 1 << 47;
            if (loc & SIGN == 0 || u & OS != 0) && op & mask == pattern {
                let n = ((u & COUNT) + 1) & (OS - 1);
                self.g[RU] = (u & !COUNT) | (u & OS) | n;
            }
        } else if loc & SIGN != 0 {
            self.ru_skip = self.ru_skip.wrapping_add(1);
        }
    }
}

const SIGN: u64 = 1 << 63;
/// 로컬 레지스터 링의 최대 칸 수(8 MiB). 이보다 깊으면 가장 오래된 칸을 메모리로 내보낸다
const RING_MAX: usize = 1 << 20;

/// 명령의 주소 w에서 읽는다(크기에 맞춰 정렬)
fn load<B: Bus>(bus: &mut B, c: &Ctx, size: Size) -> Result<u64, Stop> {
    bus.load(size.align(c.w), size).map_err(|_| mem_fault(c.loc, c.w))
}


fn mem_fault(loc: u64, addr: u64) -> Stop {
    Stop::Fault(Fault::Memory { loc, addr })
}

fn illegal(c: &Ctx) -> Stop {
    Stop::Fault(Fault::Illegal { loc: c.loc, inst: c.inst })
}
