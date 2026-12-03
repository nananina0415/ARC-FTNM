#ifndef _FS_H
#define _FS_H

#include "fatfs/ff.h"

// mmixware 핸들 번호 기준 (0=stdin, 1=stdout, 2=stderr, 3~= 일반 파일)
#define FD_STDIN   0
#define FD_STDOUT  1
#define FD_STDERR  2
#define MAX_FILES  16

// 읽기 전용 파일의 클러스터 링크 맵 칸 수(FatFs fast seek). 조각 하나에 2칸, 맨 앞 1칸.
// 조각이 이보다 많은 파일은 링크 맵 없이 FAT 체인을 따라간다
#define FS_LINKMAP_ITEMS 64

// 열린 파일 슬롯. 핸들 번호로 인덱싱
typedef struct {
    FIL   fil;                        // FatFs 파일 객체
    int   used;                       // 슬롯 사용 중 여부
    DWORD linkmap[FS_LINKMAP_ITEMS];  // fil.cltbl이 가리킨다(읽기 전용으로 열었을 때)
} MMIX_FILE;

extern MMIX_FILE file_table[MAX_FILES];

// sys.c의 파일 함수가 호출한다
int  file_open (int handle, const char* path, const char* mode);
int  file_close(int handle);
long file_read (int handle, void* buf, long size, long count);
long file_write(int handle, const void* buf, long size, long count);
int  file_seek (int handle, long offset, int whence);
long file_tell (int handle);

// 파일 교체 작업(sys_file_replace_async). 인터럽트가 없어 poll·wait를 부를 때마다 한 단계씩 진행한다:
// <경로>.tmp 열기 → FILE_JOB_CHUNK 바이트씩 쓰기 → 닫기 → 대상을 <경로>.bak으로 옮기고 .tmp를 대상으로 바꾼 뒤 .bak 지우기.
// 실패하면 .tmp를 지우고, 대상을 .bak으로 옮긴 뒤였으면 되돌린다
#define FILE_JOBS      4
#define FILE_JOB_CHUNK 4096
#define FILE_JOB_PATH  128   // 경로 최대 길이(끝 0 포함, .tmp·.bak을 붙일 자리 제외)

long file_job_start(const char* path, const void* buffer, long size);  // 작업 번호, 접수 실패 -1
long file_job_poll (long job);  // 진행 중 0, 성공 1, 실패·잘못된 번호 -1
long file_job_wait (long job);  // 끝까지 진행하고 번호를 푼다. 성공 0, 실패·잘못된 번호 -1

#endif
