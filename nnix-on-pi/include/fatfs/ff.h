#ifndef NNIX_PI_FF_H
#define NNIX_PI_FF_H

// 파이용 FatFs 호환층. 메뉴와 앱이 FatFs로 직접 부르는 함수만 POSIX 파일로 제공한다(runtime/c/ff_posix.c).
// 이름·값·반환 규약은 FatFs R0.15(nnix-os/third_party/fatfs/ff.h)와 같다.
// 경로: "/"로 시작하면 nnix SD 루트(환경 변수 NNIX_ROOT) 기준, 아니면 게임 폴더(현재 디렉터리) 기준이다.
// FIL·DIR의 obj.sclust는 FatFs의 시작 클러스터 대신 그 경로의 번호다(kernel_exec_app이 경로로 되돌린다).

#include <stdint.h>
#include <stdio.h>

typedef unsigned int UINT;
typedef unsigned char BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef uint64_t QWORD;
typedef char TCHAR;
typedef QWORD FSIZE_t;
typedef DWORD LBA_t;

#define FF_LFN_BUF 255
#define FF_SFN_BUF 12
// 파일 시스템 경로(nnix_pi_path 결과) 버퍼 크기
#define NNIX_PI_PATH_MAX 1024

typedef enum {
    FR_OK = 0,
    FR_DISK_ERR,
    FR_INT_ERR,
    FR_NOT_READY,
    FR_NO_FILE,
    FR_NO_PATH,
    FR_INVALID_NAME,
    FR_DENIED,
    FR_EXIST,
    FR_INVALID_OBJECT,
    FR_WRITE_PROTECTED,
    FR_INVALID_DRIVE,
    FR_NOT_ENABLED,
    FR_NO_FILESYSTEM,
    FR_MKFS_ABORTED,
    FR_TIMEOUT,
    FR_LOCKED,
    FR_NOT_ENOUGH_CORE,
    FR_TOO_MANY_OPEN_FILES,
    FR_INVALID_PARAMETER
} FRESULT;

#define FA_READ          0x01
#define FA_WRITE         0x02
#define FA_OPEN_EXISTING 0x00
#define FA_CREATE_NEW    0x04
#define FA_CREATE_ALWAYS 0x08
#define FA_OPEN_ALWAYS   0x10
#define FA_OPEN_APPEND   0x30

#define AM_RDO 0x01
#define AM_HID 0x02
#define AM_SYS 0x04
#define AM_DIR 0x10
#define AM_ARC 0x20

typedef struct {
    DWORD sclust;  // 경로 번호(ff_posix.c)
    FSIZE_t objsize;
} FFOBJID;

typedef struct {
    FFOBJID obj;
    FILE* fp;
} FIL;

typedef struct {
    FFOBJID obj;
    void* dir;  // DIR* (dirent.h)
    char path[NNIX_PI_PATH_MAX];
} DIR;

typedef struct {
    FSIZE_t fsize;
    WORD fdate;
    WORD ftime;
    BYTE fattrib;
    TCHAR altname[FF_SFN_BUF + 1];
    TCHAR fname[FF_LFN_BUF + 1];
} FILINFO;

typedef struct {
    int unused;
} FATFS;

FRESULT f_open(FIL* fp, const TCHAR* path, BYTE mode);
FRESULT f_close(FIL* fp);
FRESULT f_read(FIL* fp, void* buff, UINT btr, UINT* br);
FRESULT f_write(FIL* fp, const void* buff, UINT btw, UINT* bw);
FRESULT f_lseek(FIL* fp, FSIZE_t ofs);
FRESULT f_truncate(FIL* fp);
FRESULT f_sync(FIL* fp);
FRESULT f_opendir(DIR* dp, const TCHAR* path);
FRESULT f_closedir(DIR* dp);
FRESULT f_readdir(DIR* dp, FILINFO* fno);
FRESULT f_mkdir(const TCHAR* path);
FRESULT f_unlink(const TCHAR* path);
FRESULT f_rename(const TCHAR* path_old, const TCHAR* path_new);
FRESULT f_stat(const TCHAR* path, FILINFO* fno);
FRESULT f_mount(FATFS* fs, const TCHAR* path, BYTE opt);

FSIZE_t f_tell(FIL* fp);
FSIZE_t f_size(FIL* fp);
int f_eof(FIL* fp);

// nnix 경로를 파일 시스템 절대 경로로 바꿔 out(NNIX_PI_PATH_MAX바이트)에 쓰고 out을 돌려준다. 너무 길면 NULL.
// 런타임의 다른 부분(proc.c, files.rs)도 쓴다
const char* nnix_pi_path(const char* path, char* out);
// nnix SD 루트의 파일 시스템 경로
const char* nnix_pi_root(void);

#endif
