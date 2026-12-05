// C로 둔 부분(FatFs 호환층, 실행 흐름)과 nnix 커널의 MIDI 신디사이저(nnix-os/kernel/midi.c)를 함께 빌드한다.
// 헤더는 nnix-on-pi/include(파이용)를 nnix-os/kernel보다 먼저 찾는다.
fn main() {
    let kernel = "../../nnix-os/kernel";
    println!("cargo:rerun-if-changed=c");
    println!("cargo:rerun-if-changed=../include");
    println!("cargo:rerun-if-changed={kernel}/midi.c");
    cc::Build::new()
        .files(["c/ff_posix.c", "c/dir_posix.c", "c/proc.c"])
        .file(format!("{kernel}/midi.c"))
        .include("../include")
        .include(kernel)
        .flag_if_supported("-std=gnu11")
        .compile("nnix_pi_c");
}
