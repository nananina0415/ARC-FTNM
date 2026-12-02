use mmix_vm::board;

fn main() {
    println!("mmix-vm: 보드 {}, RAM {:#x} bytes", board::NAME, board::MEM_SIZE);
}
