//! 읽어 둔 명령어 캐시. 같은 주소의 명령을 다시 실행할 때 버스·메모리를 거쳐 다시 읽지 않는다(mmix-vm/ARCH_STUDY.md 1번).
//! 4 KB 페이지마다 명령 1024개를 "유효 표시 + 명령어"로 둔다(명령어 0은 TRAP 0,0,0이라 유효 표시가 따로 필요하다).
//! CPU가 store하는 주소의 페이지에 읽어 둔 명령이 있으면 그 페이지를 비운다. 버스의 코드 세대(부트 겹침 등)가 바뀌면 전부 비운다.

use std::collections::HashMap;

const PAGE_BITS: u32 = 12;
const PER_PAGE: usize = 1 << (PAGE_BITS - 2);
const VALID: u64 = 1 << 32;
/// 최근 페이지를 찾는 직접 사상 표 칸 수
const RECENT: usize = 64;
/// "읽어 둔 명령이 있는 페이지" 비트를 두는 주소 범위(이 위의 주소는 store로 코드가 바뀌지 않는다: RAM 밖의 MMIO·ROM)
const TRACKED_PAGES: u64 = 1 << (30 - PAGE_BITS);

pub struct ICache {
    pages: Vec<Box<[u64; PER_PAGE]>>,
    /// 페이지 번호 → pages 색인
    index: HashMap<u64, usize>,
    /// (페이지 번호 + 1, pages 색인). 0이면 빈 칸
    recent: [(u64, usize); RECENT],
    /// 페이지 번호마다 읽어 둔 명령이 있는지(TRACKED_PAGES 아래만)
    code: Vec<u64>,
    generation: u64,
}

impl ICache {
    pub fn new() -> ICache {
        ICache {
            pages: Vec::new(),
            index: HashMap::new(),
            recent: [(0, 0); RECENT],
            code: vec![0; (TRACKED_PAGES / 64) as usize],
            generation: 0,
        }
    }

    /// 전부 비운다
    pub fn flush(&mut self) {
        self.pages.clear();
        self.index.clear();
        self.recent = [(0, 0); RECENT];
        self.code.fill(0);
    }

    /// 버스의 코드 세대가 바뀌었으면 비운다
    #[inline]
    pub fn check_generation(&mut self, generation: u64) {
        if generation != self.generation {
            self.flush();
            self.generation = generation;
        }
    }

    /// `loc`의 읽어 둔 명령어(없으면 None)와 그 칸 위치
    #[inline]
    pub fn get(&mut self, loc: u64) -> (Option<u32>, usize, usize) {
        let key = loc >> PAGE_BITS;
        let slot = (key as usize) & (RECENT - 1);
        let page = if self.recent[slot].0 == key + 1 { self.recent[slot].1 } else { self.page(key, slot) };
        let i = ((loc >> 2) as usize) & (PER_PAGE - 1);
        let e = self.pages[page][i];
        ((e & VALID != 0).then_some(e as u32), page, i)
    }

    /// `get`이 None을 돌려준 칸(`loc`)에 읽은 명령어를 넣는다
    #[inline]
    pub fn put(&mut self, loc: u64, page: usize, i: usize, inst: u32) {
        self.pages[page][i] = VALID | inst as u64;
        let key = loc >> PAGE_BITS;
        if key < TRACKED_PAGES {
            self.code[(key / 64) as usize] |= 1 << (key % 64);
        }
    }

    fn page(&mut self, key: u64, slot: usize) -> usize {
        let page = match self.index.get(&key) {
            Some(&p) => p,
            None => {
                let p = self.pages.len();
                self.pages.push(Box::new([0; PER_PAGE]));
                self.index.insert(key, p);
                p
            }
        };
        self.recent[slot] = (key + 1, page);
        page
    }

    /// CPU가 `addr`에 썼다: 그 페이지에 읽어 둔 명령이 있으면 비운다
    #[inline]
    pub fn store(&mut self, addr: u64) {
        let key = addr >> PAGE_BITS;
        if key >= TRACKED_PAGES || self.code[(key / 64) as usize] & (1 << (key % 64)) == 0 {
            return;
        }
        self.code[(key / 64) as usize] &= !(1 << (key % 64));
        if let Some(&p) = self.index.get(&key) {
            self.pages[p].fill(0);
        }
    }
}

impl Default for ICache {
    fn default() -> Self {
        ICache::new()
    }
}
