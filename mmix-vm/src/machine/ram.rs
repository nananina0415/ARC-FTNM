//! 게스트 RAM. 64 KB 단위로 처음 쓸 때 잡는다(쓰지 않은 곳은 0으로 읽힌다). 값은 빅엔디언.

const CHUNK_BITS: u32 = 16;
const CHUNK: usize = 1 << CHUNK_BITS;

pub struct Ram {
    size: u64,
    chunks: Vec<Option<Box<[u8; CHUNK]>>>,
}

impl Ram {
    pub fn new(size: u64) -> Ram {
        let n = size.div_ceil(CHUNK as u64) as usize;
        Ram { size, chunks: (0..n).map(|_| None).collect() }
    }

    pub fn size(&self) -> u64 {
        self.size
    }

    pub fn contains(&self, addr: u64, len: u64) -> bool {
        addr < self.size && len <= self.size - addr
    }

    /// `addr`부터 `len`(1~8)바이트를 빅엔디언 값으로 읽는다. 범위는 호출하는 쪽이 확인한다
    pub fn read(&self, addr: u64, len: u64) -> u64 {
        let (c, o) = ((addr >> CHUNK_BITS) as usize, (addr as usize) & (CHUNK - 1));
        match &self.chunks[c] {
            None => 0,
            Some(chunk) if o + len as usize <= CHUNK => {
                chunk[o..o + len as usize].iter().fold(0, |v, &b| (v << 8) | b as u64)
            }
            Some(_) => (0..len).fold(0, |v, i| (v << 8) | self.byte(addr + i) as u64),
        }
    }

    /// `value`의 하위 `len`바이트를 `addr`부터 빅엔디언으로 쓴다
    pub fn write(&mut self, addr: u64, len: u64, value: u64) {
        for i in 0..len {
            self.set_byte(addr + i, (value >> (8 * (len - 1 - i))) as u8);
        }
    }

    pub fn byte(&self, addr: u64) -> u8 {
        let c = (addr >> CHUNK_BITS) as usize;
        self.chunks[c].as_ref().map_or(0, |chunk| chunk[(addr as usize) & (CHUNK - 1)])
    }

    pub fn set_byte(&mut self, addr: u64, value: u8) {
        let c = (addr >> CHUNK_BITS) as usize;
        let chunk = self.chunks[c].get_or_insert_with(|| Box::new([0; CHUNK]));
        chunk[(addr as usize) & (CHUNK - 1)] = value;
    }
}
