//! 읽어 둔 명령어 캐시. 같은 주소의 명령을 다시 실행할 때 버스·메모리를 거쳐 다시 읽지 않는다(mmix-vm/ARCH_STUDY.md 1번).
//! 4 KB 페이지마다 명령 1024개를 "유효 표시 + 명령어"로 둔다(명령어 0은 TRAP 0,0,0이라 유효 표시가 따로 필요하다).
//! 페이지들은 벡터 하나에 이어 붙이고(페이지 p는 p×1024부터), 지금 실행 중인 페이지의 시작 위치를 기억해 순차 실행에서는 표를 찾지 않는다.
//! CPU가 store하는 주소의 페이지에 읽어 둔 명령이 있으면 그 페이지를 비운다. 버스의 코드 세대(부트 겹침 등)가 바뀌면 전부 비운다.

use std::collections::HashMap;

const PAGE_BITS: u32 = 12;
const PER_PAGE: usize = 1 << (PAGE_BITS - 2);
const VALID: u64 = 1 << 32;
/// 최근 페이지를 찾는 직접 사상 표 칸 수
const RECENT: usize = 64;
/// "읽어 둔 명령이 있는 페이지" 비트를 두는 주소 범위(이 위의 주소는 store로 코드가 바뀌지 않는다: RAM 밖의 MMIO·ROM)
const TRACKED_PAGES: u64 = 1 << (30 - PAGE_BITS);
/// 지금 페이지가 없음을 나타내는 페이지 번호(주소 >> 12는 2^52보다 작다)
const NO_PAGE: u64 = u64::MAX;

pub struct ICache {
    /// 페이지들의 항목. 페이지 p의 명령 i는 entries[p×PER_PAGE + i]
    entries: Vec<u64>,
    /// 페이지 번호 → entries 안 시작 위치
    index: HashMap<u64, usize>,
    /// (페이지 번호 + 1, 시작 위치). 0이면 빈 칸
    recent: [(u64, usize); RECENT],
    /// 지금 실행 중인 페이지 번호와 시작 위치
    current: (u64, usize),
    /// 페이지 번호마다 읽어 둔 명령이 있는지(TRACKED_PAGES 아래만)
    code: Vec<u64>,
    generation: u64,
}

impl ICache {
    pub fn new() -> ICache {
        ICache {
            entries: Vec::new(),
            index: HashMap::new(),
            recent: [(0, 0); RECENT],
            current: (NO_PAGE, 0),
            code: vec![0; (TRACKED_PAGES / 64) as usize],
            generation: 0,
        }
    }

    /// 전부 비운다
    pub fn flush(&mut self) {
        self.entries.clear();
        self.index.clear();
        self.recent = [(0, 0); RECENT];
        self.current = (NO_PAGE, 0);
        self.code.fill(0);
    }

    /// 버스의 코드 세대가 바뀌었으면 비우고 참
    #[inline]
    pub fn check_generation(&mut self, generation: u64) -> bool {
        if generation != self.generation {
            self.flush();
            self.generation = generation;
            return true;
        }
        false
    }

    #[inline]
    pub fn same_generation(&self, generation: u64) -> bool {
        generation == self.generation
    }

    /// 페이지 번호마다 읽어 둔 명령이 있는지의 비트 표 주소(번역 코드가 store 때 본다). 표는 다시 잡지 않는다
    pub fn code_bits(&self) -> u64 {
        self.code.as_ptr() as u64
    }

    /// `loc`의 읽어 둔 명령어(없으면 None)와 그 칸 위치
    #[inline(always)]
    pub fn get(&mut self, loc: u64) -> (Option<u32>, usize) {
        let key = loc >> PAGE_BITS;
        if key != self.current.0 {
            self.switch(key);
        }
        let slot = self.current.1 + (((loc >> 2) as usize) & (PER_PAGE - 1));
        let e = self.entries[slot];
        ((e & VALID != 0).then_some(e as u32), slot)
    }

    /// 지금 페이지를 `key`로 바꾼다(최근 표, 없으면 색인, 그래도 없으면 새 페이지)
    #[inline(never)]
    fn switch(&mut self, key: u64) {
        let r = (key as usize) & (RECENT - 1);
        let base = if self.recent[r].0 == key + 1 {
            self.recent[r].1
        } else {
            let base = match self.index.get(&key) {
                Some(&b) => b,
                None => {
                    let b = self.entries.len();
                    self.entries.resize(b + PER_PAGE, 0);
                    self.index.insert(key, b);
                    b
                }
            };
            self.recent[r] = (key + 1, base);
            base
        };
        self.current = (key, base);
    }

    /// `get`이 None을 돌려준 칸(`loc`, `slot`)에 읽은 명령어를 넣는다
    #[inline]
    pub fn put(&mut self, loc: u64, slot: usize, inst: u32) {
        self.entries[slot] = VALID | inst as u64;
        let key = loc >> PAGE_BITS;
        if key < TRACKED_PAGES {
            self.code[(key / 64) as usize] |= 1 << (key % 64);
        }
    }

    /// CPU가 `addr`에 썼다: 그 페이지에 읽어 둔 명령이 있으면 비우고 참
    #[inline]
    pub fn store(&mut self, addr: u64) -> bool {
        let key = addr >> PAGE_BITS;
        if key >= TRACKED_PAGES || self.code[(key / 64) as usize] & (1 << (key % 64)) == 0 {
            return false;
        }
        self.code[(key / 64) as usize] &= !(1 << (key % 64));
        if let Some(&b) = self.index.get(&key) {
            self.entries[b..b + PER_PAGE].fill(0);
        }
        true
    }
}

impl Default for ICache {
    fn default() -> Self {
        ICache::new()
    }
}
