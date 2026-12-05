#ifndef _PROC_H
#define _PROC_H

#include <stdint.h>

// BIOS를 통해 앱을 로드·실행. 성공 시 반환하지 않음.
// OS·앱 → BIOS 전달:
//   $255 = 파일 크기(상위 32비트)와 실행파일 클러스터(하위 32비트). 크기 0은 루트 항목에서 크기를 확인한다.
//   $254 = 게임 디렉토리 클러스터(상위 32비트)와 링크파일 클러스터(하위 32비트). 없으면 각각 0.
//   $253 = 연속 크래시 횟수 (정상 실행·종료는 0, kernel_crash는 이전 값 + 1)
//   $252 = 크래시 원인 (sys.h CRASH_*, 크래시가 아니면 0). 앱의 G가 253일 수 있어 GO 전에 PUT rG,252로
//          $252를 전역으로 만든다.
//
// BIOS(로더) → 앱 전달 (UNSAVE로 설정, crt0.s가 받음):
//   $0 = 실행파일 클러스터, $1 = BIOS가 받은 $254, $2 = RAM 크기(mem_size)
//   $3 = 연속 크래시 횟수 (BIOS가 받은 $253 그대로)
//   $4 = 크래시 원인 (BIOS가 받은 $252 그대로)
//   rS = 두 스택의 기준점. 실행파일 헤더의 fix_end와 mem_size로 계산한다.
//     gap         = (mem_size - fix_end) mod 128
//     unfix_start = fix_end + gap
//     unfix_size  = mem_size - unfix_start
//     rS          = unfix_start + unfix_size * 3/4
//   배치 전체는 mem.h 참고.
long proc_execve(uint32_t exe_cluster, uint32_t exe_size, uint32_t link_cluster, uint32_t directory_cluster,
                 long crash_count, long crash_cause);
int proc_folder_apps_supported(void);

#endif
