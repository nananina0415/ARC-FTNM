//! 폴트 오류 코드. FPGA PowerControl(mmix-fpga/pseudo/power/power.pseudo)과 같은 16비트 코드이고, 맨 앞 자리가 종류다.
//!   0x1nnn CPU(1 접근 오류, 2 미지원·무효 명령, 3 산술 trip)  0x2nnn 보드  0x3nnn BIOS  0x4nnn 커널  0x5nnn 알 수 없음
//! VM 프로세스의 종료 코드는 종류(1~5)이고, 전체 코드와 설명은 표준 오류로 낸다.

use crate::cpu::Fault;

/// CPU가 멈춘 원인의 오류 코드(FPGA와 같은 규칙)
pub fn cpu_code(f: &Fault) -> u16 {
    match f {
        Fault::Fetch { .. } | Fault::Memory { .. } => 0x1001,
        Fault::Illegal { .. } => 0x1002,
    }
}

/// 종료 코드로 쓸 종류(코드의 맨 앞 자리). 0이면 5(알 수 없음)
pub fn kind(code: u16) -> i32 {
    match code >> 12 {
        k @ 1..=5 => k as i32,
        _ => 5,
    }
}

/// 오류 코드의 뜻
pub fn describe(code: u16) -> String {
    let n = code & 0xfff;
    let (kind, what) = match code >> 12 {
        1 => ("CPU", match n {
            1 => "접근 오류(명령 읽기 또는 데이터 읽기·쓰기 실패)",
            2 => "미지원·무효 명령",
            3 => "산술 trip",
            _ => "알 수 없는 CPU 원인",
        }),
        2 => ("보드", match n {
            1 => "MMIO 타임아웃",
            2 => "DDR(AXI) 타임아웃",
            _ => "알 수 없는 보드 원인",
        }),
        // nnix-os/rom/rom.inc ERR_*
        3 => ("BIOS", match n {
            1 => "ERR_SD: SD 카드 초기화 실패",
            2 => "ERR_MOUNT: FAT32 마운트 실패",
            3 => "ERR_NO_OS: 루트 디렉토리에 NNIX.OS가 없음",
            4 => "ERR_NO_EXE: 실행파일을 찾지 못함",
            5 => "ERR_READ: SD 읽기 실패",
            6 => "ERR_IMAGE: 실행파일 형식이 잘못됨",
            7 => "ERR_MEM: 실행파일이 RAM에 들어가지 않음",
            _ => "알 수 없는 BIOS 오류",
        }),
        // nnix-os/kernel/sys.h KERNEL_FAULT_*
        4 => ("커널", match n {
            1 => "KERNEL_FAULT_NO_OS: nnix.os를 찾지 못함",
            _ => "알 수 없는 커널 오류",
        }),
        _ => ("알 수 없음", "분류할 수 없는 오류"),
    };
    format!("{kind}: {what}")
}
