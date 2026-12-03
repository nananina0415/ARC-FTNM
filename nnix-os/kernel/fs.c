// FPGA 전용 — sys.c의 파일 함수에서 호출
#include "fs.h"
#include "../libc/stdio.h"

MMIX_FILE file_table[MAX_FILES];

// 모드 문자열 → FatFs 오픈 플래그 변환
static BYTE mode_flags(const char* mode) {
    int plus = 0;
    const char* p = mode;
    while (*p) { if (*p++ == '+') { plus = 1; break; } }
    switch (mode[0]) {
    case 'r': return plus ? FA_READ | FA_WRITE | FA_OPEN_EXISTING
                          : FA_READ | FA_OPEN_EXISTING;
    case 'w': return plus ? FA_READ | FA_WRITE | FA_CREATE_ALWAYS
                          : FA_WRITE | FA_CREATE_ALWAYS;
    case 'a': return plus ? FA_READ | FA_WRITE | FA_OPEN_ALWAYS
                          : FA_WRITE | FA_OPEN_ALWAYS;
    }
    return FA_READ | FA_OPEN_EXISTING;
}

int file_open(int handle, const char* path, const char* mode) {
    if (handle < FD_STDERR + 1 || handle >= MAX_FILES) return -1;
    if (file_table[handle].used) return -1;
    MMIX_FILE* f = &file_table[handle];
    BYTE flags = mode_flags(mode);
    FRESULT r = f_open(&f->fil, path, flags);
    if (r != FR_OK) return -1;
    f->used = 1;
    // 읽기 전용 파일은 클러스터 링크 맵을 만들어 seek·읽기가 FAT 체인을 따라가지 않게 한다(fast seek).
    // 링크 맵이 있는 파일은 크기를 늘릴 수 없어 쓰기 파일에는 만들지 않는다
    if (flags == (FA_READ | FA_OPEN_EXISTING)) {
        f->linkmap[0] = FS_LINKMAP_ITEMS;
        f->fil.cltbl = f->linkmap;
        if (f_lseek(&f->fil, CREATE_LINKMAP) != FR_OK)
            f->fil.cltbl = 0;
    }
    return 0;
}

int file_close(int handle) {
    if (handle < 0 || handle >= MAX_FILES || !file_table[handle].used) return -1;
    FRESULT r = f_close(&file_table[handle].fil);
    file_table[handle].used = 0;
    return (r == FR_OK) ? 0 : -1;
}

long file_read(int handle, void* buf, long size, long count) {
    if (handle < 0 || handle >= MAX_FILES || !file_table[handle].used) return -1;
    UINT br = 0;
    FRESULT r = f_read(&file_table[handle].fil, buf, (UINT)(size * count), &br);
    if (r != FR_OK) return -1;
    return (size > 0) ? (long)(br / (UINT)size) : 0;
}

long file_write(int handle, const void* buf, long size, long count) {
    if (handle < 0 || handle >= MAX_FILES || !file_table[handle].used) return -1;
    UINT bw = 0;
    FRESULT r = f_write(&file_table[handle].fil, buf, (UINT)(size * count), &bw);
    if (r != FR_OK) return -1;
    return (size > 0) ? (long)(bw / (UINT)size) : 0;
}

int file_seek(int handle, long offset, int whence) {
    if (handle < 0 || handle >= MAX_FILES || !file_table[handle].used) return -1;
    FIL* fp = &file_table[handle].fil;
    FSIZE_t pos;
    switch (whence) {
        case SEEK_SET: pos = (FSIZE_t)offset;                break;
        case SEEK_CUR: pos = f_tell(fp) + (FSIZE_t)offset;   break;
        case SEEK_END: pos = f_size(fp) + (FSIZE_t)offset;   break;
    default: return -1;
    }
    return (f_lseek(fp, pos) == FR_OK) ? 0 : -1;
}

long file_tell(int handle) {
    if (handle < 0 || handle >= MAX_FILES || !file_table[handle].used) return -1;
    return (long)f_tell(&file_table[handle].fil);
}

// ── 파일 교체 작업 ─────────────────────────────────────────────

enum { JOB_FREE, JOB_OPEN, JOB_WRITE, JOB_CLOSE, JOB_SWAP, JOB_DONE, JOB_FAILED };

typedef struct {
    int         state;
    char        path[FILE_JOB_PATH];
    char        temp[FILE_JOB_PATH + 4];    // <경로>.tmp
    char        backup[FILE_JOB_PATH + 4];  // <경로>.bak
    const BYTE* buffer;
    long        size;
    long        done;                       // 쓴 바이트 수
    FIL         fil;
} file_job_t;

static file_job_t jobs[FILE_JOBS];

// dst = src + suffix. src 길이는 호출하는 쪽이 FILE_JOB_PATH 미만으로 확인한다
static void path_with(char* dst, const char* src, const char* suffix) {
    while (*src) *dst++ = *src++;
    while (*suffix) *dst++ = *suffix++;
    *dst = 0;
}

static void job_fail(file_job_t* j) {
    f_unlink(j->temp);
    j->state = JOB_FAILED;
}

// 한 단계 진행한다
static void job_step(file_job_t* j) {
    switch (j->state) {
    case JOB_OPEN:
        if (f_open(&j->fil, j->temp, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) {
            j->state = JOB_FAILED;
            return;
        }
        j->state = JOB_WRITE;
        return;
    case JOB_WRITE: {
        long chunk = j->size - j->done;
        if (chunk > FILE_JOB_CHUNK) chunk = FILE_JOB_CHUNK;
        if (chunk > 0) {
            UINT bw = 0;
            if (f_write(&j->fil, j->buffer + j->done, (UINT)chunk, &bw) != FR_OK || bw != (UINT)chunk) {
                f_close(&j->fil);
                job_fail(j);
                return;
            }
            j->done += chunk;
        }
        if (j->done == j->size) j->state = JOB_CLOSE;
        return;
    }
    case JOB_CLOSE:
        if (f_close(&j->fil) != FR_OK) {
            job_fail(j);
            return;
        }
        j->state = JOB_SWAP;
        return;
    case JOB_SWAP: {
        // FatFs의 f_rename은 대상이 있으면 실패하므로 대상을 .bak으로 옮긴 뒤 바꾼다
        f_unlink(j->backup);
        FRESULT r = f_rename(j->path, j->backup);
        int moved = (r == FR_OK);
        if (!moved && r != FR_NO_FILE) {
            job_fail(j);
            return;
        }
        if (f_rename(j->temp, j->path) != FR_OK) {
            if (moved) f_rename(j->backup, j->path);
            job_fail(j);
            return;
        }
        if (moved) f_unlink(j->backup);
        j->state = JOB_DONE;
        return;
    }
    }
}

static file_job_t* job_at(long job) {
    if (job < 0 || job >= FILE_JOBS || jobs[job].state == JOB_FREE) return 0;
    return &jobs[job];
}

long file_job_start(const char* path, const void* buffer, long size) {
    if (!path || size < 0 || (size > 0 && !buffer)) return -1;
    long length = 0;
    while (path[length]) length++;
    if (length == 0 || length >= FILE_JOB_PATH) return -1;
    for (long i = 0; i < FILE_JOBS; i++) {
        file_job_t* j = &jobs[i];
        if (j->state != JOB_FREE) continue;
        path_with(j->path, path, "");
        path_with(j->temp, path, ".tmp");
        path_with(j->backup, path, ".bak");
        j->buffer = (const BYTE*)buffer;
        j->size = size;
        j->done = 0;
        j->state = JOB_OPEN;
        return i;
    }
    return -1;
}

long file_job_poll(long job) {
    file_job_t* j = job_at(job);
    if (!j) return -1;
    if (j->state != JOB_DONE && j->state != JOB_FAILED) job_step(j);
    return j->state == JOB_DONE ? 1 : j->state == JOB_FAILED ? -1 : 0;
}

long file_job_wait(long job) {
    file_job_t* j = job_at(job);
    if (!j) return -1;
    while (j->state != JOB_DONE && j->state != JOB_FAILED) job_step(j);
    long result = j->state == JOB_DONE ? 0 : -1;
    j->state = JOB_FREE;
    return result;
}
