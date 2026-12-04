//! 자주 실행하는 게스트 코드 블록을 호스트 기계어로 바꿔 실행한다(mmix-vm/JIT_PLAN.md). 코드 생성은 Cranelift.
//!
//! 블록: 한 4 KB 페이지 안에서 분기·JMP·GO·PUSH·POP, 또는 직접 번역하지 않는 명령까지, 최대 MAX_LEN개.
//!   직접 번역하지 않는 명령은 블록 끝에서 해석기(`Cpu::exec_one`)로 실행한다.
//! 블록은 (PC, rL, rG)마다 따로 만든다. 그러면 $X가 로컬·마진·전역 중 무엇인지가 번역할 때 정해진다.
//! 레지스터는 블록 안에서 호스트 값으로 들고 다니다가 블록을 나갈 때와 helper 앞에서 Cpu에 쓴다.
//! 명령 수(icount)는 블록을 나갈 때 한 번에 더한다. rI가 블록 안에서 0이 될 수 있으면 해석기로 돌린다(`Cpu::run`).
//! RAM 읽기·쓰기는 번역 코드가 덩어리 표로 바로 한다. MMIO, 아직 잡지 않은 덩어리, 읽어 둔 코드가 있는 페이지는 helper로 간다.
//!
//! 번역은 번역 스레드가 한다. 기계 스레드는 요청만 하고 그동안 해석기로 실행하며, 디스패처가 결과를 받아 블록 표에 넣는다.
//! 번역하는 동안 그 페이지의 코드가 바뀌었거나(페이지 버전) 전부 버렸으면(세대) 결과를 버린다.
//!
//! 블록 연결: 분기·JMP·PUSHJ·블록 끝의 출구마다 연결 칸이 있다. 칸에 다음 블록이 있고 명령 수가 `Cpu::jit_limit` 안이면
//! 디스패처로 돌아가지 않고 그 블록으로 꼬리 호출한다(호출 규약 tail). 칸이 비었으면 칸 번호를 `Cpu::jit_link`에 두고 돌아가며,
//! 디스패처가 다음 블록을 찾으면 칸을 채운다. 블록을 버리면 그 블록으로 들어오는 칸을 비운다.
//! 디스패처는 기본 호출 규약의 입구 함수(`entry`)로 블록을 부른다. 입구 함수는 전부 버려도 남는 별도 모듈에 있다.

use super::bus::{Bus, Size};
use super::opcode::*;
use super::special::{RC, RH, RI, RJ, RL, RQ, RU};
use super::{Cpu, mem_fault};
use cranelift_codegen::Context;
use cranelift_codegen::ir::condcodes::IntCC;
use cranelift_codegen::ir::{AbiParam, InstBuilder, MemFlagsData, SigRef, Signature, Type, Value, types};
use cranelift_codegen::isa::CallConv;
use cranelift_frontend::{FunctionBuilder, FunctionBuilderContext};
use cranelift_jit::{JITBuilder, JITModule};
use cranelift_module::{Module, default_libcall_names};
use std::collections::{HashMap, HashSet};
use std::mem::offset_of;
use std::sync::mpsc::{Receiver, Sender, channel};

/// 입구 함수: (블록, Cpu 포인터, 버스 포인터) → 상태(0 계속, 2 멈춤: `Cpu::jit_stop`)
pub type EntryFn = unsafe extern "C" fn(usize, *mut u8, *mut u8) -> u32;

/// 블록 하나의 최대 명령 수
pub const MAX_LEN: usize = 64;
/// 같은 (PC, rL, rG)를 이만큼 해석한 뒤 번역을 요청한다
const HOT: u16 = 256;
/// 블록 캐시(직접 사상) 칸 수의 비트
const CACHE_BITS: u32 = 14;
/// 번역 코드가 이만큼 쌓이면 전부 버리고 다시 시작한다(무효화한 블록의 코드는 이때 돌려받는다)
const CODE_LIMIT: usize = 64 << 20;
/// 출구 연결 칸 수. 다 쓰면 전부 버리고 다시 시작한다
const SLOTS: usize = 1 << 20;
/// 블록 하나의 출구 연결 칸 최대 수(분기의 두 출구)
const SLOTS_PER_BLOCK: usize = 2;

pub const STATUS_OK: u32 = 0;
pub const STATUS_STOP: u32 = 2;
/// h_store: 썼고, 블록을 끝낸다(읽어 둔 코드 무효화, 버스 확인 요청, 코드 세대 바뀜)
const STORE_EXIT: u32 = 1;

#[derive(Clone, Copy, Default, PartialEq, Eq)]
enum State {
    #[default]
    Empty,
    Counting,
    /// 번역을 요청했고 결과를 기다린다
    Pending,
    Ready,
    /// 첫 명령부터 해석기가 맡아야 하거나 번역에 실패해서 블록을 만들지 않는다
    Never,
}

/// 블록 캐시 칸. 번역한 블록은 `Jit::blocks`에 있고, 칸이 밀려나도 다시 찾는다
#[derive(Clone, Copy, Default)]
struct Entry {
    pc: u64,
    lg: u32,
    count: u16,
    state: State,
    len: u8,
    f: usize,
}

struct BlockInfo {
    /// 0이면 Never
    f: usize,
    len: u32,
    /// 이 블록으로 연결된 출구 칸
    incoming: Vec<u32>,
}

/// 블록 조회 결과
pub enum Lookup {
    Run(usize, u32),
    Compile,
    Interpret,
}

/// helper 주소(버스 종류마다 다르다)
#[derive(Clone, Copy)]
struct Helpers {
    next: i64,
    push: i64,
    pop: i64,
    exec: i64,
    load: i64,
    store: i64,
    dest: i64,
}

/// 번역 스레드에 보내는 일
enum Message {
    Compile(Request),
    /// 지금까지의 코드를 모두 버린다
    Flush,
}

struct Request {
    pc: u64,
    lg: u32,
    big_l: u32,
    big_g: u32,
    insts: Vec<(u64, u32)>,
    helpers: Helpers,
    /// 연결 칸 표 주소와 이 블록이 쓸 첫 칸
    slots: i64,
    slot_start: usize,
    epoch: u64,
    page_ver: u64,
}

/// 번역 결과. f가 0이면 실패
struct Done {
    pc: u64,
    lg: u32,
    f: usize,
    len: u32,
    bytes: usize,
    epoch: u64,
    page_ver: u64,
}

pub struct Jit {
    /// 입구 함수 주소(EntryFn)와 그것을 담은 모듈(버리지 않는다)
    pub entry: usize,
    _entry_module: JITModule,
    to_worker: Sender<Message>,
    from_worker: Receiver<Done>,
    cache: Vec<Entry>,
    blocks: HashMap<(u64, u32), BlockInfo>,
    /// 번역을 기다리는 블록
    pending: HashSet<(u64, u32)>,
    /// 페이지 번호 → 그 페이지에서 시작하는 블록
    pages: HashMap<u64, Vec<(u64, u32)>>,
    /// 페이지 번호 → 무효화 횟수(번역 중에 바뀐 페이지의 결과를 버린다)
    page_ver: HashMap<u64, u64>,
    /// 전부 버린 횟수
    epoch: u64,
    /// 출구 연결 칸(다음 블록 주소, 0이면 비어 있음). 다시 잡지 않는다
    slots: Box<[u64]>,
    next_slot: usize,
    code_bytes: usize,
}

// JITModule은 포인터를 들고 있어 Send가 아니다. Jit은 그것을 가진 Cpu를 실행하는 스레드 하나에서만 쓴다
unsafe impl Send for Jit {}

fn flags() -> MemFlagsData {
    MemFlagsData::trusted()
}

fn guest_flags() -> MemFlagsData {
    MemFlagsData::new().with_notrap()
}

/// 블록 함수 시그니처: (Cpu, 버스) → 상태, 호출 규약 tail
fn block_sig() -> Signature {
    let mut s = Signature::new(CallConv::Tail);
    s.params.push(AbiParam::new(types::I64));
    s.params.push(AbiParam::new(types::I64));
    s.returns.push(AbiParam::new(types::I32));
    s
}

/// 코드 생성기. 꼬리 호출에는 프레임 포인터가 필요하다(Cranelift 제약)
fn new_module() -> Option<JITModule> {
    let flags = [("opt_level", "none"), ("preserve_frame_pointers", "true"), ("enable_verifier", "false")];
    let builder = JITBuilder::with_flags(&flags, default_libcall_names()).ok()?;
    Some(JITModule::new(builder))
}

/// 입구 함수(기본 호출 규약으로 블록을 부른다)를 담은 모듈
fn new_entry() -> Option<(JITModule, usize)> {
    let mut module = new_module()?;
    let mut ctx = module.make_context();
    let mut fctx = FunctionBuilderContext::new();
    let sig = &mut ctx.func.signature;
    for _ in 0..3 {
        sig.params.push(AbiParam::new(types::I64));
    }
    sig.returns.push(AbiParam::new(types::I32));
    let frontend = module.isa().frontend_config();
    let mut b = FunctionBuilder::new(&mut ctx.func, &mut fctx);
    let tail = b.import_signature(block_sig());
    let start = b.create_block();
    b.append_block_params_for_function_params(start);
    b.switch_to_block(start);
    let p = b.block_params(start).to_vec();
    let call = b.ins().call_indirect(tail, p[0], &[p[1], p[2]]);
    let r = b.inst_results(call)[0];
    b.ins().return_(&[r]);
    b.seal_all_blocks();
    b.finalize(frontend);
    let id = module.declare_anonymous_function(&ctx.func.signature).ok()?;
    module.define_function(id, &mut ctx).ok()?;
    module.finalize_definitions().ok()?;
    let entry = module.get_finalized_function(id) as usize;
    Some((module, entry))
}

/// 번역 스레드: 요청을 차례로 번역해 돌려준다
fn worker(rx: Receiver<Message>, tx: Sender<Done>) {
    let mut compiler = Compiler::new();
    for m in rx {
        match m {
            Message::Flush => {
                if let Some(c) = compiler.take() {
                    // 기계 스레드가 블록 표·연결 칸을 비운 뒤 보낸다. 이 코드를 가리키는 곳이 없다
                    unsafe { c.module.free_memory() };
                }
                compiler = Compiler::new();
            }
            Message::Compile(r) => {
                let built = compiler.as_mut().and_then(|c| c.build(&r));
                let (f, bytes) = built.unwrap_or((0, 0));
                let done = Done {
                    pc: r.pc,
                    lg: r.lg,
                    f,
                    len: r.insts.len() as u32,
                    bytes,
                    epoch: r.epoch,
                    page_ver: r.page_ver,
                };
                if tx.send(done).is_err() {
                    return;
                }
            }
        }
    }
}

/// 번역 스레드의 코드 생성기
struct Compiler {
    module: JITModule,
    ctx: Context,
    fctx: FunctionBuilderContext,
}

impl Compiler {
    fn new() -> Option<Compiler> {
        let module = new_module()?;
        let ctx = module.make_context();
        Some(Compiler { module, ctx, fctx: FunctionBuilderContext::new() })
    }

    /// 블록을 번역해 (주소, 코드 바이트 수)
    fn build(&mut self, r: &Request) -> Option<(usize, usize)> {
        let module = &mut self.module;
        module.clear_context(&mut self.ctx);
        self.ctx.func.signature = block_sig();
        let ptr = types::I64;
        let call_conv = module.isa().default_call_conv();
        let helper_sig = |params: &[Type], ret: Type| {
            let mut s = Signature::new(call_conv);
            s.params.extend(params.iter().map(|&t| AbiParam::new(t)));
            s.returns.push(AbiParam::new(ret));
            s
        };
        let sig_exec = helper_sig(&[ptr, ptr, types::I64, types::I32], types::I32);
        let sig_load = helper_sig(&[ptr, ptr, types::I64, types::I32, types::I64, types::I64], types::I64);
        let sig_store = helper_sig(&[ptr, ptr, types::I64, types::I32, types::I64, types::I64, types::I64], types::I32);
        let sig_dest = helper_sig(&[ptr, ptr, types::I32, types::I64], types::I32);
        let sig_next = helper_sig(&[ptr, ptr], types::I64);
        let sig_push = helper_sig(&[ptr, ptr, types::I32, types::I64, types::I32], types::I32);
        let sig_pop = helper_sig(&[ptr, ptr, types::I32, types::I64, types::I64], types::I32);

        let frontend = module.isa().frontend_config();
        let mut b = FunctionBuilder::new(&mut self.ctx.func, &mut self.fctx);
        let sigs = Sigs {
            exec: b.import_signature(sig_exec),
            load: b.import_signature(sig_load),
            store: b.import_signature(sig_store),
            dest: b.import_signature(sig_dest),
            tail: b.import_signature(block_sig()),
            next: b.import_signature(sig_next),
            push: b.import_signature(sig_push),
            pop: b.import_signature(sig_pop),
        };
        let entry = b.create_block();
        b.append_block_params_for_function_params(entry);
        b.switch_to_block(entry);
        let cpu = b.block_params(entry)[0];
        let bus = b.block_params(entry)[1];
        let mut g = Gen {
            b,
            cpu,
            bus,
            l_base: cpu,
            o: cpu,
            mask: cpu,
            chunks: cpu,
            ram_size: cpu,
            boot: cpu,
            code_bits: cpu,
            cache: vec![None; 512],
            big_l: r.big_l,
            big_g: r.big_g,
            neg: r.pc >> 63 != 0,
            sigs,
            helpers: r.helpers,
            slots: r.slots,
            next_slot: r.slot_start,
            stop: None,
        };
        g.reload_ring();
        g.chunks = g.cpu_load(types::I64, offset_of!(Cpu, jit_chunks));
        g.ram_size = g.cpu_load(types::I64, offset_of!(Cpu, jit_ram_size));
        g.boot = g.cpu_load(types::I64, offset_of!(Cpu, jit_boot));
        g.code_bits = g.cpu_load(types::I64, offset_of!(Cpu, jit_code_bits));
        g.translate(&r.insts);
        g.finish_stop();
        debug_assert!(g.next_slot <= r.slot_start + SLOTS_PER_BLOCK);
        g.b.seal_all_blocks();
        g.b.finalize(frontend);

        let id = module.declare_anonymous_function(&self.ctx.func.signature).ok()?;
        if module.define_function(id, &mut self.ctx).is_err() {
            module.clear_context(&mut self.ctx);
            return None;
        }
        let bytes = self.ctx.compiled_code().map_or(0, |c| c.code_info().total_size as usize);
        module.clear_context(&mut self.ctx);
        module.finalize_definitions().ok()?;
        Some((module.get_finalized_function(id) as usize, bytes))
    }
}

/// (rL, rG)를 표 열쇠 하나로
pub fn lg_key(big_l: u32, big_g: u32) -> u32 {
    big_l | (big_g << 16)
}

fn index(pc: u64, lg: u32) -> usize {
    let h = (pc >> 2) ^ (pc >> (2 + CACHE_BITS)) ^ (lg as u64).wrapping_mul(0x9e37_79b9);
    (h as usize) & ((1 << CACHE_BITS) - 1)
}

impl Jit {
    /// 호스트가 64비트가 아니거나 코드 생성기를 만들 수 없으면 None(해석기만 쓴다)
    pub fn new() -> Option<Jit> {
        if usize::BITS != 64 {
            return None;
        }
        let (entry_module, entry) = new_entry()?;
        let (to_worker, rx) = channel();
        let (tx, from_worker) = channel();
        std::thread::Builder::new().name("mmix-jit".into()).spawn(move || worker(rx, tx)).ok()?;
        Some(Jit {
            entry,
            _entry_module: entry_module,
            to_worker,
            from_worker,
            cache: vec![Entry::default(); 1 << CACHE_BITS],
            blocks: HashMap::new(),
            pending: HashSet::new(),
            pages: HashMap::new(),
            page_ver: HashMap::new(),
            epoch: 0,
            slots: vec![0u64; SLOTS].into_boxed_slice(),
            next_slot: 0,
            code_bytes: 0,
        })
    }

    /// 번역한 코드를 모두 버린다. 블록을 실행하는 중에는 부르지 않는다
    pub fn flush(&mut self) {
        self.epoch += 1;
        self.cache.fill(Entry::default());
        self.blocks.clear();
        self.pending.clear();
        self.pages.clear();
        self.slots.fill(0);
        self.next_slot = 0;
        self.code_bytes = 0;
        let _ = self.to_worker.send(Message::Flush);
    }

    /// 블록 하나를 버린다: 그 블록으로 들어오는 연결 칸을 비우고 캐시에서 뺀다
    fn remove(&mut self, key: (u64, u32)) {
        if let Some(b) = self.blocks.remove(&key) {
            for s in b.incoming {
                self.slots[s as usize] = 0;
            }
        }
        let e = &mut self.cache[index(key.0, key.1)];
        if e.pc == key.0 && e.lg == key.1 {
            *e = Entry::default();
        }
    }

    /// 그 페이지의 코드가 바뀌었다: 그 페이지에서 시작하는 블록을 버린다(코드 메모리는 flush 때 돌려받는다).
    /// 블록은 페이지를 넘지 않는다. 번역 중인 그 페이지의 블록은 결과가 와도 버린다
    pub fn invalidate_page(&mut self, page: u64) {
        *self.page_ver.entry(page).or_insert(0) += 1;
        if let Some(list) = self.pages.remove(&page) {
            for key in list {
                self.remove(key);
            }
        }
        self.pending.retain(|k| k.0 >> 12 != page);
    }

    #[inline(always)]
    pub fn lookup(&mut self, pc: u64, lg: u32) -> Lookup {
        let i = index(pc, lg);
        let e = &mut self.cache[i];
        if e.pc == pc && e.lg == lg {
            match e.state {
                State::Ready => return Lookup::Run(e.f, e.len as u32),
                State::Never | State::Pending => return Lookup::Interpret,
                State::Counting => {
                    e.count += 1;
                    return if e.count >= HOT { Lookup::Compile } else { Lookup::Interpret };
                }
                State::Empty => {}
            }
        }
        self.refill(i, pc, lg)
    }

    /// 블록 캐시에 번역한 블록이 있으면 그 주소(세지도, 번역하지도 않는다)
    #[inline]
    pub fn probe(&self, pc: u64, lg: u32) -> usize {
        let e = &self.cache[index(pc, lg)];
        if e.pc == pc && e.lg == lg && e.state == State::Ready { e.f } else { 0 }
    }

    /// 캐시 칸이 다른 블록이면 블록 표에서 찾아 채우고, 없으면 세기 시작한다
    #[cold]
    fn refill(&mut self, i: usize, pc: u64, lg: u32) -> Lookup {
        if let Some(b) = self.blocks.get(&(pc, lg)) {
            let state = if b.f != 0 { State::Ready } else { State::Never };
            self.cache[i] = Entry { pc, lg, count: 0, state, len: b.len as u8, f: b.f };
            return if b.f != 0 { Lookup::Run(b.f, b.len) } else { Lookup::Interpret };
        }
        let state = if self.pending.contains(&(pc, lg)) { State::Pending } else { State::Counting };
        self.cache[i] = Entry { pc, lg, count: 1, state, len: 0, f: 0 };
        Lookup::Interpret
    }

    /// 출구 칸 `slot`(블록이 `Cpu::jit_link`에 남긴 값 - 1)을 블록 (pc, lg)에 잇는다
    pub fn link(&mut self, slot: u64, pc: u64, lg: u32) {
        let s = slot as usize;
        if s >= self.next_slot {
            return;
        }
        if let Some(b) = self.blocks.get_mut(&(pc, lg)) {
            // 명령 수 한도로 돌아온 출구는 이미 이어져 있다
            if b.f != 0 && self.slots[s] != b.f as u64 {
                self.slots[s] = b.f as u64;
                b.incoming.push(s as u32);
            }
        }
    }

    fn install(&mut self, pc: u64, lg: u32, f: usize, len: u32) {
        self.blocks.insert((pc, lg), BlockInfo { f, len, incoming: Vec::new() });
        self.pages.entry(pc >> 12).or_default().push((pc, lg));
        let state = if f != 0 { State::Ready } else { State::Never };
        self.cache[index(pc, lg)] = Entry { pc, lg, count: 0, state, len: len as u8, f };
    }

    /// 번역 요청이 남아 있는지
    #[inline]
    pub fn has_pending(&self) -> bool {
        !self.pending.is_empty()
    }

    /// 번역 스레드의 결과를 받아 블록 표에 넣는다(디스패처가 블록을 실행하기 전에)
    pub fn poll(&mut self) {
        let mut got = false;
        while let Ok(d) = self.from_worker.try_recv() {
            let key = (d.pc, d.lg);
            let current = d.epoch == self.epoch
                && self.page_ver.get(&(d.pc >> 12)).copied().unwrap_or(0) == d.page_ver
                && self.pending.remove(&key);
            if !current {
                continue;
            }
            self.code_bytes += d.bytes;
            self.install(d.pc, d.lg, d.f, d.len);
            got = true;
        }
        // 다른 코어가 쓴 코드를 이 코어가 실행하기 전에 명령 흐름을 맞춘다
        #[cfg(target_arch = "aarch64")]
        if got {
            unsafe { std::arch::asm!("isb") };
        }
        #[cfg(not(target_arch = "aarch64"))]
        let _ = got;
    }

    /// 블록 `insts`(연속한 (주소, 명령어))의 번역을 요청한다. 첫 명령을 직접 번역할 수 없으면 블록을 만들지 않는다
    pub fn request<B: Bus>(&mut self, insts: Vec<(u64, u32)>, big_l: u32, big_g: u32) {
        let (pc, lg) = (insts[0].0, lg_key(big_l, big_g));
        if !native(insts[0].1) {
            self.install(pc, lg, 0, 0);
            return;
        }
        if self.code_bytes > CODE_LIMIT || self.next_slot + SLOTS_PER_BLOCK > SLOTS {
            self.flush();
        }
        let slot_start = self.next_slot;
        self.next_slot += SLOTS_PER_BLOCK;
        let request = Request {
            pc,
            lg,
            big_l,
            big_g,
            insts,
            helpers: Helpers {
                next: h_next::<B> as *const () as i64,
                push: h_push::<B> as *const () as i64,
                pop: h_pop::<B> as *const () as i64,
                exec: h_exec::<B> as *const () as i64,
                load: h_load::<B> as *const () as i64,
                store: h_store::<B> as *const () as i64,
                dest: h_dest::<B> as *const () as i64,
            },
            slots: self.slots.as_ptr() as i64,
            slot_start,
            epoch: self.epoch,
            page_ver: self.page_ver.get(&(pc >> 12)).copied().unwrap_or(0),
        };
        if self.to_worker.send(Message::Compile(request)).is_ok() {
            self.pending.insert((pc, lg));
            let e = &mut self.cache[index(pc, lg)];
            if e.pc == pc && e.lg == lg {
                e.state = State::Pending;
            }
        }
    }
}

/// 이 명령을 번역 코드가 직접 실행하는지(아니면 해석기로 넘기고 블록을 끝낸다)
pub fn native(inst: u32) -> bool {
    let op = (inst >> 24) as u8;
    let (yy, zz) = (((inst >> 8) & 0xff) as usize, (inst & 0xff) as usize);
    match op {
        ADDU | ADDUI | SUBU | SUBUI | IIADDU..=XVIADDUI | NEGU | NEGUI => true,
        OR | ORI | ORN | ORNI | NOR | NORI | XOR | XORI | AND | ANDI | ANDN | ANDNI | NAND | NANDI | NXOR | NXORI => true,
        SLU | SLUI | SR | SRI | SRU | SRUI | CMP | CMPI | CMPU | CMPUI | MULU | MULUI => true,
        CSN..=ZSEVI | SETH..=ANDNL | LDB..=LDOUI => true,
        STBU | STBUI | STWU | STWUI | STTU | STTUI | STO | STOI | STOU | STOUI | STCO | STCOI => true,
        BN..=PBEVB | JMP | JMPB | GETA | GETAB | GO | GOI => true,
        PUSHJ | PUSHJB | PUSHGO | PUSHGOI | POP => true,
        GET => yy == 0 && zz < 32 && !matches!(zz, RC | RI | RU | RQ),
        PUT | PUTI => ((inst >> 16) & 0xff) as usize == RJ && yy == 0,
        _ => false,
    }
}

/// 이 명령 뒤에서 블록을 끝내는지(분기·JMP·GO·PUSH·POP, 또는 해석기로 넘기는 명령)
pub fn ends_block(inst: u32) -> bool {
    let op = (inst >> 24) as u8;
    matches!(op, BN..=PBEVB | JMP | JMPB | GO | GOI | PUSHJ | PUSHJB | PUSHGO | PUSHGOI | POP) || !native(inst)
}

struct Sigs {
    exec: SigRef,
    load: SigRef,
    store: SigRef,
    dest: SigRef,
    /// 다음 블록 꼬리 호출
    tail: SigRef,
    next: SigRef,
    push: SigRef,
    pop: SigRef,
}

/// 번역 중인 블록의 상태
struct Gen<'a> {
    b: FunctionBuilder<'a>,
    cpu: Value,
    bus: Value,
    /// 로컬 링의 시작 주소, rO/8, 링 마스크(모두 i64)
    l_base: Value,
    o: Value,
    mask: Value,
    /// RAM 덩어리 표, RAM 크기, 부트 겹침 표시(bool) 주소, 코드 페이지 비트 표
    chunks: Value,
    ram_size: Value,
    boot: Value,
    code_bits: Value,
    /// 칸 0..256: g[r](특수 레지스터와 전역), 256..512: 로컬 $r. (값, Cpu에 아직 쓰지 않았는지)
    cache: Vec<Option<(Value, bool)>>,
    big_l: u32,
    big_g: u32,
    /// 음수 주소의 블록(rU의 ru_skip도 센다)
    neg: bool,
    sigs: Sigs,
    helpers: Helpers,
    /// 출구 연결 칸 표의 주소와 다음에 쓸 칸 번호
    slots: i64,
    next_slot: usize,
    /// 블록이 공유하는 멈춤 출구(params: PC, 센 명령 수)
    stop: Option<cranelift_codegen::ir::Block>,
}

const G_OFF: usize = offset_of!(Cpu, g);

impl Gen<'_> {
    fn cpu_load(&mut self, ty: Type, off: usize) -> Value {
        self.b.ins().load(ty, flags(), self.cpu, off as i32)
    }

    fn cpu_store(&mut self, v: Value, off: usize) {
        self.b.ins().store(flags(), v, self.cpu, off as i32);
    }

    fn konst(&mut self, v: u64) -> Value {
        self.b.ins().iconst(types::I64, v as i64)
    }

    fn reload_ring(&mut self) {
        self.l_base = self.cpu_load(types::I64, offset_of!(Cpu, l_base));
        let o = self.cpu_load(types::I32, offset_of!(Cpu, o));
        self.o = self.b.ins().uextend(types::I64, o);
        let m = self.cpu_load(types::I32, offset_of!(Cpu, lmask));
        self.mask = self.b.ins().uextend(types::I64, m);
    }

    /// $r의 칸(마진이면 None)
    fn slot(&self, r: usize) -> Option<usize> {
        if r as u32 >= self.big_g {
            Some(r)
        } else if (r as u32) < self.big_l {
            Some(256 + r)
        } else {
            None
        }
    }

    fn local_addr(&mut self, r: usize) -> Value {
        let i = self.b.ins().iadd_imm_s(self.o, r as i64);
        let i = self.b.ins().band(i, self.mask);
        let off = self.b.ins().ishl_imm_u(i, 3);
        self.b.ins().iadd(self.l_base, off)
    }

    fn load_slot(&mut self, s: usize) -> Value {
        if let Some((v, _)) = self.cache[s] {
            return v;
        }
        let v = if s < 256 {
            self.cpu_load(types::I64, G_OFF + 8 * s)
        } else {
            let a = self.local_addr(s - 256);
            self.b.ins().load(types::I64, flags(), a, 0)
        };
        self.cache[s] = Some((v, false));
        v
    }

    /// $r의 값(마진 레지스터는 0)
    fn reg(&mut self, r: usize) -> Value {
        match self.slot(r) {
            Some(s) => self.load_slot(s),
            None => self.konst(0),
        }
    }

    /// 짝수 opcode는 $Z, 홀수 opcode는 즉치값 Z
    fn z(&mut self, op: u8, zz: usize) -> Value {
        if op & 1 != 0 { self.konst(zz as u64) } else { self.reg(zz) }
    }

    fn set_slot(&mut self, s: usize, v: Value) {
        self.cache[s] = Some((v, true));
    }

    /// 들고 있는 값 중 Cpu에 쓰지 않은 것을 쓴다. `clean`이면 쓴 것으로 표시한다(블록이 이어지는 경로)
    fn writeback(&mut self, clean: bool) {
        for s in 0..self.cache.len() {
            if let Some((v, true)) = self.cache[s] {
                if s < 256 {
                    self.cpu_store(v, G_OFF + 8 * s);
                } else {
                    let a = self.local_addr(s - 256);
                    self.b.ins().store(flags(), v, a, 0);
                }
                if clean {
                    self.cache[s] = Some((v, false));
                }
            }
        }
    }

    /// 명령 수를 `k`만큼 센다(블록을 나갈 때)
    fn count(&mut self, k: u32) {
        if k == 0 {
            return;
        }
        let off = offset_of!(Cpu, icount);
        let c = self.cpu_load(types::I64, off);
        let c = self.b.ins().iadd_imm_s(c, k as i64);
        self.cpu_store(c, off);
        if self.neg {
            let off = offset_of!(Cpu, ru_skip);
            let c = self.cpu_load(types::I64, off);
            let c = self.b.ins().iadd_imm_s(c, k as i64);
            self.cpu_store(c, off);
        }
    }


    /// helper가 PC를 정한 뒤의 출구: 상태가 STATUS_OK이면 h_next가 찾은 블록으로 꼬리 호출하고, 없으면 돌아간다
    fn exit_dynamic(&mut self, status: Value) {
        let next = self.b.create_block();
        let go = self.b.create_block();
        let f = self.b.append_block_param(go, types::I64);
        let back = self.b.create_block();
        self.b.ins().brif(status, back, &[], next, &[]);

        self.b.switch_to_block(next);
        let (cpu, bus) = (self.cpu, self.bus);
        let target = self.call(self.sigs.next, self.helpers.next, &[cpu, bus]);
        self.b.ins().brif(target, go, &[target.into()], back, &[]);

        self.b.switch_to_block(go);
        self.b.ins().return_call_indirect(self.sigs.tail, f, &[cpu, bus]);

        self.b.switch_to_block(back);
        self.b.ins().return_(&[status]);
    }

    /// 다음 블록으로 이을 수 있는 출구(분기·JMP·블록 끝). 연결 칸에 블록이 있고 명령 수가 jit_limit 안이면 꼬리 호출하고,
    /// 아니면 칸 번호 + 1을 jit_link에 두고 돌아간다. 다음 블록의 rL은 이 출구의 rL(big_l)이다
    fn exit_chain(&mut self, pc: u64, k: u32) {
        self.writeback(false);
        let pcv = self.konst(pc);
        self.cpu_store(pcv, offset_of!(Cpu, pc));
        let off = offset_of!(Cpu, icount);
        let c = self.cpu_load(types::I64, off);
        let c = self.b.ins().iadd_imm_s(c, k as i64);
        self.cpu_store(c, off);
        if self.neg {
            let off = offset_of!(Cpu, ru_skip);
            let s = self.cpu_load(types::I64, off);
            let s = self.b.ins().iadd_imm_s(s, k as i64);
            self.cpu_store(s, off);
        }
        let slot = self.next_slot;
        self.next_slot += 1;
        let chain = self.b.create_block();
        let go = self.b.create_block();
        let next = self.b.append_block_param(go, types::I64);
        let back = self.b.create_block();
        let limit = self.cpu_load(types::I64, offset_of!(Cpu, jit_limit));
        let within = self.b.ins().icmp(IntCC::UnsignedLessThanOrEqual, c, limit);
        self.b.ins().brif(within, chain, &[], back, &[]);

        self.b.switch_to_block(chain);
        let a = self.konst((self.slots + 8 * slot as i64) as u64);
        let f = self.b.ins().load(types::I64, flags(), a, 0);
        self.b.ins().brif(f, go, &[f.into()], back, &[]);

        self.b.switch_to_block(go);
        let (cpu, bus) = (self.cpu, self.bus);
        self.b.ins().return_call_indirect(self.sigs.tail, next, &[cpu, bus]);

        self.b.switch_to_block(back);
        let link = self.konst(slot as u64 + 1);
        self.cpu_store(link, offset_of!(Cpu, jit_link));
        let s = self.b.ins().iconst(types::I32, STATUS_OK as i64);
        self.b.ins().return_(&[s]);
    }

    /// helper가 멈춤(STATUS_STOP)을 돌려주면 명령 `loc` 앞까지 `k`개를 세고 나간다(PC는 해석기처럼 loc + 4).
    /// 멈춤은 기계를 끝내므로(메모리 오류, HALT) 블록 하나에 공유 출구 하나를 두고, 들고 있는 레지스터는 rJ만 쓴다(폴트 보고용)
    fn stop_if(&mut self, status: Value, loc: u64, k: u32) {
        let stop = match self.stop {
            Some(s) => s,
            None => {
                let s = self.b.create_block();
                self.b.append_block_param(s, types::I64);
                self.b.append_block_param(s, types::I64);
                self.stop = Some(s);
                s
            }
        };
        if let Some((v, true)) = self.cache[RJ] {
            self.cpu_store(v, G_OFF + 8 * RJ);
        }
        let go = self.b.create_block();
        let pc = self.konst(loc.wrapping_add(4));
        let k = self.konst(k as u64);
        self.b.ins().brif(status, stop, &[pc.into(), k.into()], go, &[]);
        self.b.switch_to_block(go);
    }

    /// 공유 멈춤 출구의 몸체(블록 끝에 한 번)
    fn finish_stop(&mut self) {
        let Some(stop) = self.stop else { return };
        self.b.switch_to_block(stop);
        let pc = self.b.block_params(stop)[0];
        let k = self.b.block_params(stop)[1];
        self.cpu_store(pc, offset_of!(Cpu, pc));
        let off = offset_of!(Cpu, icount);
        let c = self.cpu_load(types::I64, off);
        let c = self.b.ins().iadd(c, k);
        self.cpu_store(c, off);
        if self.neg {
            let off = offset_of!(Cpu, ru_skip);
            let s = self.cpu_load(types::I64, off);
            let s = self.b.ins().iadd(s, k);
            self.cpu_store(s, off);
        }
        let s = self.b.ins().iconst(types::I32, STATUS_STOP as i64);
        self.b.ins().return_(&[s]);
    }

    fn call(&mut self, sig: SigRef, addr: i64, args: &[Value]) -> Value {
        let f = self.b.ins().iconst(types::I64, addr);
        let call = self.b.ins().call_indirect(sig, f, args);
        self.b.inst_results(call)[0]
    }

    /// $X를 결과 레지스터로 정한다. 마진이면 rL을 xx + 1로 늘린다(해석기의 install_dest).
    /// 링이 넘치지 않으면 여기서 새 로컬을 0으로 채우고 rL을 쓴다. 넘치면 helper가 링을 늘리거나 내보낸다
    fn prepare_dest(&mut self, xx: usize, loc: u64, k: u32) {
        if self.slot(xx).is_some() {
            return;
        }
        let (old_l, new_l) = (self.big_l, xx as u32 + 1);
        // 특수 레지스터는 helper가 바꿀 수 있어(rL, 링이 넘치면 rS) 쓰고 잊는다
        for s in 0..32 {
            if let Some((v, true)) = self.cache[s] {
                self.cpu_store(v, G_OFF + 8 * s);
            }
            self.cache[s] = None;
        }
        // 늘린 뒤 링에 든 칸 수 o + rL - s가 링 크기보다 작으면 넘치지 않는다
        let s = self.cpu_load(types::I32, offset_of!(Cpu, s));
        let o = self.b.ins().ireduce(types::I32, self.o);
        let used = self.b.ins().iadd_imm_s(o, new_l as i64);
        let used = self.b.ins().isub(used, s);
        let used = self.b.ins().uextend(types::I64, used);
        let fits = self.b.ins().icmp(IntCC::UnsignedLessThanOrEqual, used, self.mask);
        let fast = self.b.create_block();
        let slow = self.b.create_block();
        let merge = self.b.create_block();
        let base = self.b.append_block_param(merge, types::I64);
        let mask = self.b.append_block_param(merge, types::I64);
        self.b.ins().brif(fits, fast, &[], slow, &[]);

        self.b.switch_to_block(fast);
        let zero = self.konst(0);
        for r in old_l as usize..xx {
            let a = self.local_addr(r);
            self.b.ins().store(flags(), zero, a, 0);
        }
        let l32 = self.b.ins().iconst(types::I32, new_l as i64);
        self.cpu_store(l32, offset_of!(Cpu, big_l));
        let l64 = self.konst(new_l as u64);
        self.cpu_store(l64, G_OFF + 8 * RL);
        let (b0, m0) = (self.l_base, self.mask);
        self.b.ins().jump(merge, &[b0.into(), m0.into()]);

        self.b.switch_to_block(slow);
        self.writeback(false);
        let (cpu, bus) = (self.cpu, self.bus);
        let x = self.b.ins().iconst(types::I32, xx as i64);
        let l = self.konst(loc);
        let status = self.call(self.sigs.dest, self.helpers.dest, &[cpu, bus, x, l]);
        self.stop_if(status, loc, k);
        // 링이 늘었으면 시작 주소와 마스크가 바뀌었다(rO는 그대로)
        let b1 = self.cpu_load(types::I64, offset_of!(Cpu, l_base));
        let m1 = self.cpu_load(types::I32, offset_of!(Cpu, lmask));
        let m1 = self.b.ins().uextend(types::I64, m1);
        self.b.ins().jump(merge, &[b1.into(), m1.into()]);

        self.b.switch_to_block(merge);
        self.l_base = base;
        self.mask = mask;
        self.big_l = new_l;
    }

    fn set_reg(&mut self, xx: usize, v: Value) {
        let s = self.slot(xx).expect("prepare_dest 뒤");
        self.set_slot(s, v);
    }

    /// 주소가 RAM 빠른 경로로 갈 수 있는지(i8): RAM 안이고, 부트 겹침 중의 [0, 2^16)이 아니다
    fn ram_ok(&mut self, addr: Value) -> Value {
        let in_ram = self.b.ins().icmp(IntCC::UnsignedLessThan, addr, self.ram_size);
        let low = self.b.ins().icmp_imm_u(IntCC::UnsignedLessThan, addr, 1 << 16);
        let boot = self.b.ins().load(types::I8, flags(), self.boot, 0);
        let boot = self.b.ins().icmp_imm_s(IntCC::NotEqual, boot, 0);
        let rom = self.b.ins().band(low, boot);
        let not_rom = self.b.ins().bxor_imm_u(rom, 1);
        self.b.ins().band(in_ram, not_rom)
    }

    /// 덩어리 포인터 + 덩어리 안 위치 (ram_ok가 참일 때만)
    fn chunk_ptr(&mut self, addr: Value) -> Value {
        let c = self.b.ins().ushr_imm_u(addr, 16);
        let c = self.b.ins().ishl_imm_u(c, 3);
        let e = self.b.ins().iadd(self.chunks, c);
        self.b.ins().load(types::I64, flags(), e, 0)
    }

    fn guest_type(size: u64) -> Type {
        match size {
            1 => types::I8,
            2 => types::I16,
            4 => types::I32,
            _ => types::I64,
        }
    }

    /// 주소 w에서 size바이트를 읽는다(정렬, 빅엔디언, signed면 부호 확장)
    fn load(&mut self, w: Value, size: u64, signed: bool, loc: u64, k: u32) -> Value {
        let addr = self.b.ins().band_imm_s(w, !(size as i64 - 1));
        let try_chunk = self.b.create_block();
        let fast = self.b.create_block();
        let p = self.b.append_block_param(fast, types::I64);
        let slow = self.b.create_block();
        let done = self.b.create_block();
        let v = self.b.append_block_param(done, types::I64);
        let ok = self.ram_ok(addr);
        self.b.ins().brif(ok, try_chunk, &[], slow, &[]);

        self.b.switch_to_block(try_chunk);
        let chunk = self.chunk_ptr(addr);
        self.b.ins().brif(chunk, fast, &[chunk.into()], slow, &[]);

        self.b.switch_to_block(fast);
        let off = self.b.ins().band_imm_s(addr, 0xffff);
        let a = self.b.ins().iadd(p, off);
        let ty = Self::guest_type(size);
        let raw = self.b.ins().load(ty, guest_flags(), a, 0);
        let raw = if size > 1 { self.b.ins().bswap(raw) } else { raw };
        let wide = if size == 8 { raw } else { self.b.ins().uextend(types::I64, raw) };
        self.b.ins().jump(done, &[wide.into()]);

        self.b.switch_to_block(slow);
        let (cpu, bus) = (self.cpu, self.bus);
        let sz = self.b.ins().iconst(types::I32, size as i64);
        let l = self.konst(loc);
        let r = self.call(self.sigs.load, self.helpers.load, &[cpu, bus, addr, sz, l, w]);
        let status = self.cpu_load(types::I32, offset_of!(Cpu, jit_status));
        self.stop_if(status, loc, k);
        self.b.ins().jump(done, &[r.into()]);

        self.b.switch_to_block(done);
        if signed && size < 8 {
            let ty = Self::guest_type(size);
            let n = self.b.ins().ireduce(ty, v);
            self.b.ins().sextend(types::I64, n)
        } else {
            v
        }
    }

    /// 주소 w에 value의 하위 size바이트를 쓴다. 빠른 경로가 아니면 helper가 쓴다.
    /// helper가 읽어 둔 코드를 무효화했거나 버스가 확인을 요청하면(STORE_EXIT) 블록을 끝내고, 아니면 이어 간다
    fn store(&mut self, w: Value, size: u64, value: Value, loc: u64, k: u32) {
        let addr = self.b.ins().band_imm_s(w, !(size as i64 - 1));
        let try_chunk = self.b.create_block();
        let check_code = self.b.create_block();
        let fast = self.b.create_block();
        let slow = self.b.create_block();
        let leave = self.b.create_block();
        let done = self.b.create_block();
        let ok = self.ram_ok(addr);
        self.b.ins().brif(ok, try_chunk, &[], slow, &[]);

        self.b.switch_to_block(try_chunk);
        let chunk = self.chunk_ptr(addr);
        self.b.ins().brif(chunk, check_code, &[], slow, &[]);

        // 읽어 둔 코드가 있는 페이지면 helper가 무효화한다
        self.b.switch_to_block(check_code);
        let page = self.b.ins().ushr_imm_u(addr, 12);
        let word = self.b.ins().ushr_imm_u(page, 6);
        let word = self.b.ins().ishl_imm_u(word, 3);
        let word = self.b.ins().iadd(self.code_bits, word);
        let bits = self.b.ins().load(types::I64, flags(), word, 0);
        let bit = self.b.ins().band_imm_s(page, 63);
        let bits = self.b.ins().ushr(bits, bit);
        let code = self.b.ins().band_imm_s(bits, 1);
        self.b.ins().brif(code, slow, &[], fast, &[]);

        self.b.switch_to_block(slow);
        let (cpu, bus) = (self.cpu, self.bus);
        let sz = self.b.ins().iconst(types::I32, size as i64);
        let l = self.konst(loc);
        let status = self.call(self.sigs.store, self.helpers.store, &[cpu, bus, addr, sz, value, l, w]);
        let stop = self.b.ins().icmp_imm_s(IntCC::Equal, status, STATUS_STOP as i64);
        self.stop_if(stop, loc, k);
        self.b.ins().brif(status, leave, &[], done, &[]);

        self.b.switch_to_block(leave);
        self.writeback(false);
        let pc = self.konst(loc.wrapping_add(4));
        self.cpu_store(pc, offset_of!(Cpu, pc));
        self.count(k + 1);
        let ok = self.b.ins().iconst(types::I32, STATUS_OK as i64);
        self.exit_dynamic(ok);

        // check_code에서 고른 덩어리 포인터를 그대로 쓴다(try_chunk가 두 블록을 모두 지배한다)
        self.b.switch_to_block(fast);
        let off = self.b.ins().band_imm_s(addr, 0xffff);
        let a = self.b.ins().iadd(chunk, off);
        let ty = Self::guest_type(size);
        let v = if size == 8 { value } else { self.b.ins().ireduce(ty, value) };
        let v = if size > 1 { self.b.ins().bswap(v) } else { v };
        self.b.ins().store(guest_flags(), v, a, 0);
        self.b.ins().jump(done, &[]);

        self.b.switch_to_block(done);
    }

    /// 분기·CS·ZS 조건(int::register_truth와 같다)
    fn truth(&mut self, v: Value, op: u8) -> Value {
        let c = match (op >> 1) & 3 {
            0 => self.b.ins().icmp_imm_s(IntCC::SignedLessThan, v, 0),
            1 => self.b.ins().icmp_imm_s(IntCC::Equal, v, 0),
            2 => self.b.ins().icmp_imm_s(IntCC::SignedGreaterThan, v, 0),
            _ => {
                let o = self.b.ins().band_imm_s(v, 1);
                self.b.ins().icmp_imm_s(IntCC::NotEqual, o, 0)
            }
        };
        if op & 8 != 0 { self.b.ins().bxor_imm_u(c, 1) } else { c }
    }

    fn rel(loc: u64, off: u64, bits: u32, back: bool) -> u64 {
        let d = off as i64 - if back { 1i64 << bits } else { 0 };
        loc.wrapping_add((d << 2) as u64)
    }

    fn translate(&mut self, insts: &[(u64, u32)]) {
        for (i, &(loc, inst)) in insts.iter().enumerate() {
            let k = i as u32;
            let op = (inst >> 24) as u8;
            let xx = ((inst >> 16) & 0xff) as usize;
            let yy = ((inst >> 8) & 0xff) as usize;
            let zz = (inst & 0xff) as usize;
            if !native(inst) {
                // 해석기로 넘기고 끝낸다. 그 명령은 해석기가 센다
                self.writeback(false);
                self.count(k);
                let (cpu, bus) = (self.cpu, self.bus);
                let l = self.konst(loc);
                let n = self.b.ins().iconst(types::I32, inst as i64);
                let status = self.call(self.sigs.exec, self.helpers.exec, &[cpu, bus, l, n]);
                self.exit_dynamic(status);
                return;
            }
            let x = match op {
                ADDU | ADDUI => {
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    self.b.ins().iadd(y, z)
                }
                SUBU | SUBUI => {
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    self.b.ins().isub(y, z)
                }
                IIADDU..=XVIADDUI => {
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    let s = self.b.ins().ishl_imm_u(y, (((op & 0xf) >> 1) - 3) as i64);
                    self.b.ins().iadd(s, z)
                }
                NEGU | NEGUI => {
                    let (y, z) = (self.konst(yy as u64), self.z(op, zz));
                    self.b.ins().isub(y, z)
                }
                OR | ORI | ORN | ORNI | NOR | NORI | XOR | XORI | AND | ANDI | ANDN | ANDNI | NAND | NANDI | NXOR
                | NXORI => {
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    let i = self.b.ins();
                    match op & 0xfe {
                        OR => i.bor(y, z),
                        ORN => i.bor_not(y, z),
                        NOR => {
                            let v = i.bor(y, z);
                            self.b.ins().bnot(v)
                        }
                        XOR => i.bxor(y, z),
                        AND => i.band(y, z),
                        ANDN => i.band_not(y, z),
                        NAND => {
                            let v = i.band(y, z);
                            self.b.ins().bnot(v)
                        }
                        _ => {
                            let v = i.bxor(y, z);
                            self.b.ins().bnot(v)
                        }
                    }
                }
                SLU | SLUI | SR | SRI | SRU | SRUI => {
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    let big = self.b.ins().icmp_imm_u(IntCC::UnsignedGreaterThanOrEqual, z, 64);
                    let (shifted, over) = match op & 0xfe {
                        SLU => (self.b.ins().ishl(y, z), self.konst(0)),
                        SR => (self.b.ins().sshr(y, z), self.b.ins().sshr_imm_u(y, 63)),
                        _ => (self.b.ins().ushr(y, z), self.konst(0)),
                    };
                    self.b.ins().select(big, over, shifted)
                }
                CMP | CMPI | CMPU | CMPUI => {
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    let (gt, lt) = if op & 0xfe == CMP {
                        (IntCC::SignedGreaterThan, IntCC::SignedLessThan)
                    } else {
                        (IntCC::UnsignedGreaterThan, IntCC::UnsignedLessThan)
                    };
                    let g = self.b.ins().icmp(gt, y, z);
                    let l = self.b.ins().icmp(lt, y, z);
                    let g = self.b.ins().uextend(types::I64, g);
                    let l = self.b.ins().uextend(types::I64, l);
                    self.b.ins().isub(g, l)
                }
                MULU | MULUI => {
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    let lo = self.b.ins().imul(y, z);
                    let hi = self.b.ins().umulhi(y, z);
                    self.set_slot(RH, hi);
                    lo
                }
                // CS는 조건이 아니면 $X, ZS는 0
                CSN..=ZSEVI => {
                    let other = if op < ZSN { self.reg(xx) } else { self.konst(0) };
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    let c = self.truth(y, op);
                    self.b.ins().select(c, z, other)
                }
                SETH..=ANDNL => {
                    let w = self.konst(((inst & 0xffff) as u64) << (48 - 16 * (op & 3) as u32));
                    match op & 0xfc {
                        SETH => w,
                        INCH => {
                            let x = self.reg(xx);
                            self.b.ins().iadd(x, w)
                        }
                        ORH => {
                            let x = self.reg(xx);
                            self.b.ins().bor(x, w)
                        }
                        _ => {
                            let x = self.reg(xx);
                            self.b.ins().band_not(x, w)
                        }
                    }
                }
                LDB..=LDOUI => {
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    let w = self.b.ins().iadd(y, z);
                    self.prepare_dest(xx, loc, k);
                    let size = 1u64 << ((op >> 2) & 3);
                    let v = self.load(w, size, op & 2 == 0, loc, k);
                    self.set_reg(xx, v);
                    continue;
                }
                STBU | STBUI | STWU | STWUI | STTU | STTUI | STO | STOI | STOU | STOUI | STCO | STCOI => {
                    let value = if op & 0xfe == STCO { self.konst(xx as u64) } else { self.reg(xx) };
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    let w = self.b.ins().iadd(y, z);
                    let size = if op & 0xfe == STCO { 8 } else { 1u64 << ((op >> 2) & 3) };
                    self.store(w, size, value, loc, k);
                    continue;
                }
                GETA | GETAB => self.konst(Self::rel(loc, (inst & 0xffff) as u64, 16, op & 1 != 0)),
                GET => self.load_slot(zz),
                PUT | PUTI => {
                    let z = self.z(op, zz);
                    self.set_slot(RJ, z);
                    continue;
                }
                BN..=PBEVB => {
                    let v = self.reg(xx);
                    let c = self.truth(v, op);
                    let target = Self::rel(loc, (inst & 0xffff) as u64, 16, op & 1 != 0);
                    let taken = self.b.create_block();
                    let fall = self.b.create_block();
                    self.b.ins().brif(c, taken, &[], fall, &[]);
                    self.b.switch_to_block(taken);
                    self.exit_chain(target, k + 1);
                    self.b.switch_to_block(fall);
                    self.exit_chain(loc.wrapping_add(4), k + 1);
                    return;
                }
                JMP | JMPB => {
                    let target = Self::rel(loc, (inst & 0xff_ffff) as u64, 24, op & 1 != 0);
                    self.exit_chain(target, k + 1);
                    return;
                }
                // PUSHJ·PUSHGO: 해석기처럼 $X를 결과 레지스터로 정한 뒤 helper가 레지스터 스택을 민다(rO가 바뀐다).
                // 밀고 난 rL은 번역할 때 정해진다: $X가 전역이면 0, 아니면 rL - (X + 1)
                PUSHJ | PUSHJB | PUSHGO | PUSHGOI => {
                    let dynamic = if op & 0xfe == PUSHGO {
                        let (y, z) = (self.reg(yy), self.z(op, zz));
                        Some(self.b.ins().iadd(y, z))
                    } else {
                        None
                    };
                    self.prepare_dest(xx, loc, k);
                    self.writeback(true);
                    let (cpu, bus) = (self.cpu, self.bus);
                    let x = self.b.ins().iconst(types::I32, xx as i64);
                    let l = self.konst(loc);
                    let o = self.b.ins().iconst(types::I32, op as i64);
                    let status = self.call(self.sigs.push, self.helpers.push, &[cpu, bus, x, l, o]);
                    self.stop_if(status, loc, k);
                    self.big_l = if xx as u32 >= self.big_g { 0 } else { self.big_l - xx as u32 - 1 };
                    for c in self.cache.iter_mut() {
                        *c = None;
                    }
                    self.reload_ring();
                    match dynamic {
                        None => {
                            let target = Self::rel(loc, (inst & 0xffff) as u64, 16, op & 1 != 0);
                            self.exit_chain(target, k);
                        }
                        Some(t) => {
                            self.cpu_store(t, offset_of!(Cpu, pc));
                            self.count(k);
                            let ok = self.b.ins().iconst(types::I32, STATUS_OK as i64);
                            self.exit_dynamic(ok);
                        }
                    }
                    return;
                }
                // POP: helper가 레지스터 스택을 되돌리고 PC를 정한다(rL·PC가 실행 중에 정해진다)
                POP => {
                    self.writeback(false);
                    self.count(k);
                    let (cpu, bus) = (self.cpu, self.bus);
                    let x = self.b.ins().iconst(types::I32, xx as i64);
                    let yz = self.konst((inst & 0xffff) as u64);
                    let l = self.konst(loc);
                    let status = self.call(self.sigs.pop, self.helpers.pop, &[cpu, bus, x, yz, l]);
                    self.exit_dynamic(status);
                    return;
                }
                // GO: $X ← 다음 명령 주소, PC ← $Y + Z
                GO | GOI => {
                    let (y, z) = (self.reg(yy), self.z(op, zz));
                    let target = self.b.ins().iadd(y, z);
                    self.prepare_dest(xx, loc, k);
                    let next = self.konst(loc.wrapping_add(4));
                    self.set_reg(xx, next);
                    self.writeback(false);
                    self.cpu_store(target, offset_of!(Cpu, pc));
                    self.count(k + 1);
                    let ok = self.b.ins().iconst(types::I32, STATUS_OK as i64);
                    self.exit_dynamic(ok);
                    return;
                }
                _ => unreachable!("native()에 없는 명령"),
            };
            self.prepare_dest(xx, loc, k);
            self.set_reg(xx, x);
        }
        let (last, _) = insts[insts.len() - 1];
        self.exit_chain(last.wrapping_add(4), insts.len() as u32);
    }
}

/// 해석기가 실행한 명령 뒤에 이어 갈 블록(없거나 지금 이어 갈 수 없으면 0)
unsafe extern "C" fn h_next<B: Bus>(cpu: *mut Cpu, bus: *mut B) -> u64 {
    let (cpu, bus) = unsafe { (&mut *cpu, &mut *bus) };
    cpu.jit_next(bus) as u64
}

/// PUSHJ·PUSHGO의 레지스터 스택 밀기(해석기의 push)와 그 명령 세기. PC는 번역 코드가 정한다
unsafe extern "C" fn h_push<B: Bus>(cpu: *mut Cpu, bus: *mut B, xx: u32, loc: u64, op: u32) -> u32 {
    let (cpu, bus) = unsafe { (&mut *cpu, &mut *bus) };
    match cpu.push(xx as usize, loc, bus) {
        Ok(()) => {
            cpu.count(loc, op as u8);
            STATUS_OK
        }
        Err(e) => {
            cpu.jit_stop = Some(e);
            STATUS_STOP
        }
    }
}

/// POP X,YZ(해석기의 pop: 레지스터 스택을 되돌리고 PC를 정한다)와 그 명령 세기
unsafe extern "C" fn h_pop<B: Bus>(cpu: *mut Cpu, bus: *mut B, xx: u32, yz: u64, loc: u64) -> u32 {
    let (cpu, bus) = unsafe { (&mut *cpu, &mut *bus) };
    cpu.pc = loc.wrapping_add(4);
    match cpu.pop(xx as usize, yz, loc, bus) {
        Ok(()) => {
            cpu.count(loc, POP);
            STATUS_OK
        }
        Err(e) => {
            cpu.jit_stop = Some(e);
            STATUS_STOP
        }
    }
}

/// 블록 끝의 명령 하나를 해석기로 실행한다(PC와 명령 수는 해석기가 정한다)
unsafe extern "C" fn h_exec<B: Bus>(cpu: *mut Cpu, bus: *mut B, loc: u64, inst: u32) -> u32 {
    let (cpu, bus) = unsafe { (&mut *cpu, &mut *bus) };
    match cpu.exec_one(bus, loc, inst) {
        Ok(()) => STATUS_OK,
        Err(e) => {
            cpu.jit_stop = Some(e);
            STATUS_STOP
        }
    }
}

fn size_of(n: u32) -> Size {
    match n {
        1 => Size::Byte,
        2 => Size::Wyde,
        4 => Size::Tetra,
        _ => Size::Octa,
    }
}

/// 빠른 경로가 아닌 읽기(MMIO, 부트 ROM, 아직 잡지 않은 RAM 덩어리). 실패하면 jit_status를 세운다
unsafe extern "C" fn h_load<B: Bus>(cpu: *mut Cpu, bus: *mut B, addr: u64, size: u32, loc: u64, w: u64) -> u64 {
    let (cpu, bus) = unsafe { (&mut *cpu, &mut *bus) };
    match bus.load(addr, size_of(size)) {
        Ok(v) => v,
        Err(_) => {
            cpu.jit_stop = Some(mem_fault(loc, w));
            cpu.jit_status = STATUS_STOP;
            0
        }
    }
}

/// 빠른 경로가 아닌 쓰기. 읽어 둔 코드가 있는 페이지면 무효화한다.
/// 코드를 무효화했거나, 버스가 확인을 요청했거나, 코드 세대(부트 겹침)가 바뀌었으면 블록을 끝내도록 STORE_EXIT
unsafe extern "C" fn h_store<B: Bus>(
    cpu: *mut Cpu,
    bus: *mut B,
    addr: u64,
    size: u32,
    value: u64,
    loc: u64,
    w: u64,
) -> u32 {
    let (cpu, bus) = unsafe { (&mut *cpu, &mut *bus) };
    let code = cpu.code_store(addr);
    match bus.store(addr, size_of(size), value) {
        Ok(()) if code || bus.pending() || !cpu.icache.same_generation(bus.code_generation()) => STORE_EXIT,
        Ok(()) => STATUS_OK,
        Err(_) => {
            cpu.jit_stop = Some(mem_fault(loc, w));
            STATUS_STOP
        }
    }
}

/// 마진 레지스터 $xx를 결과로 쓴다: rL을 xx + 1로 늘린다(해석기의 install_dest)
unsafe extern "C" fn h_dest<B: Bus>(cpu: *mut Cpu, bus: *mut B, xx: u32, loc: u64) -> u32 {
    let (cpu, bus) = unsafe { (&mut *cpu, &mut *bus) };
    match cpu.install_dest(xx as usize, bus, loc) {
        Ok(_) => STATUS_OK,
        Err(e) => {
            cpu.jit_stop = Some(e);
            STATUS_STOP
        }
    }
}
