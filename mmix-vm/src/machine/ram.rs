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

    /// 덩어리 표의 주소(`RamView::chunks`). 덩어리마다 첫 바이트 주소이고 아직 잡지 않았으면 0이다.
    /// `Option<Box<_>>`은 None이 0인 포인터 하나로 표현된다. 표 자체는 다시 잡지 않는다
    pub fn chunk_table(&self) -> u64 {
        const _: () = assert!(CHUNK_BITS == 16);
        self.chunks.as_ptr() as u64
    }

    pub fn contains(&self, addr: u64, len: u64) -> bool {
        addr < self.size && len <= self.size - addr
    }

    /// `addr`부터 `len`(1~8)바이트를 빅엔디언 값으로 읽는다. 범위는 호출하는 쪽이 확인한다.
    /// CPU 접근은 크기에 맞춰 정렬되어 덩어리 하나 안에 있으므로 한 번에 읽는다
    #[inline]
    pub fn read(&self, addr: u64, len: u64) -> u64 {
        let (c, o) = ((addr >> CHUNK_BITS) as usize, (addr as usize) & (CHUNK - 1));
        let Some(chunk) = &self.chunks[c] else { return 0 };
        if o + len as usize > CHUNK {
            return (0..len).fold(0, |v, i| (v << 8) | self.byte(addr + i) as u64);
        }
        match len {
            8 => u64::from_be_bytes(chunk[o..o + 8].try_into().unwrap()),
            4 => u32::from_be_bytes(chunk[o..o + 4].try_into().unwrap()) as u64,
            2 => u16::from_be_bytes(chunk[o..o + 2].try_into().unwrap()) as u64,
            1 => chunk[o] as u64,
            _ => chunk[o..o + len as usize].iter().fold(0, |v, &b| (v << 8) | b as u64),
        }
    }

    /// `value`의 하위 `len`바이트를 `addr`부터 빅엔디언으로 쓴다
    #[inline]
    pub fn write(&mut self, addr: u64, len: u64, value: u64) {
        let (c, o) = ((addr >> CHUNK_BITS) as usize, (addr as usize) & (CHUNK - 1));
        let n = len as usize;
        if o + n > CHUNK {
            for i in 0..len {
                self.set_byte(addr + i, (value >> (8 * (len - 1 - i))) as u8);
            }
            return;
        }
        let chunk = self.chunks[c].get_or_insert_with(|| Box::new([0; CHUNK]));
        chunk[o..o + n].copy_from_slice(&value.to_be_bytes()[8 - n..]);
    }

    /// `addr`부터 `out.len()`바이트를 복사한다. RAM 밖은 0
    pub fn copy_out(&self, addr: u64, out: &mut [u8]) {
        let mut done = 0;
        while done < out.len() {
            let a = addr + done as u64;
            if a >= self.size {
                out[done..].fill(0);
                return;
            }
            let (c, o) = ((a >> CHUNK_BITS) as usize, (a as usize) & (CHUNK - 1));
            let n = (CHUNK - o).min(out.len() - done).min((self.size - a) as usize);
            match &self.chunks[c] {
                Some(chunk) => out[done..done + n].copy_from_slice(&chunk[o..o + n]),
                None => out[done..done + n].fill(0),
            }
            done += n;
        }
    }

    pub fn byte(&self, addr: u64) -> u8 {
        let c = (addr >> CHUNK_BITS) as usize;
        self.chunks[c].as_ref().map_or(0, |chunk| chunk[(addr as usize) & (CHUNK - 1)])
    }

    /// RAM 밖은 0
    pub fn byte_or_zero(&self, addr: u64) -> u8 {
        if addr < self.size { self.byte(addr) } else { 0 }
    }

    pub fn set_byte(&mut self, addr: u64, value: u8) {
        let c = (addr >> CHUNK_BITS) as usize;
        let chunk = self.chunks[c].get_or_insert_with(|| Box::new([0; CHUNK]));
        chunk[(addr as usize) & (CHUNK - 1)] = value;
    }
}
