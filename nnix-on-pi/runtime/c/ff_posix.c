// FatFs 호환층(include/fatfs/ff.h)의 POSIX 구현. "/"로 시작하는 경로는 nnix SD 루트, 나머지는 게임 폴더(현재 디렉터리) 기준이다.

#define _GNU_SOURCE
#include "fatfs/ff.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

// nnix SD 루트. 메뉴가 처음 뜬 디렉터리이고, 실행하는 앱에는 환경 변수 NNIX_ROOT로 물려준다
static char root[NNIX_PI_PATH_MAX];

__attribute__((constructor)) static void init_root(void) {
    const char* r = getenv("NNIX_ROOT");
    if (r && *r && strlen(r) < sizeof root) strcpy(root, r);
    else if (!getcwd(root, sizeof root)) strcpy(root, "/");
    setenv("NNIX_ROOT", root, 1);
}

const char* nnix_pi_root(void) {
    return root;
}

const char* nnix_pi_path(const char* path, char* out) {
    if (path[0] == '0' && path[1] == ':') path += 2;
    char base[NNIX_PI_PATH_MAX];
    if (*path == '/' || *path == '\\') {
        while (*path == '/' || *path == '\\') path++;
        strcpy(base, root);
    } else if (!getcwd(base, sizeof base)) {
        return NULL;
    }
    size_t n = strlen(base);
    const char* sep = *path && base[n - 1] != '/' ? "/" : "";
    int w = snprintf(out, NNIX_PI_PATH_MAX, "%s%s%s", base, sep, path);
    if (w < 0 || w >= NNIX_PI_PATH_MAX) return NULL;
    // FatFs는 "\"도 구분자로 받는다
    for (char* c = out + n; *c; c++)
        if (*c == '\\') *c = '/';
    return out;
}

// FIL·DIR.obj.sclust 대신 쓰는 경로 번호표(파일 시스템 절대 경로). 번호는 FatFs 클러스터처럼 2부터다(0은 "없음")
#define PATHS 256
static char* paths[PATHS];
static int path_count;

static DWORD path_number(const char* path) {
    for (int i = 0; i < path_count; i++)
        if (strcmp(paths[i], path) == 0) return (DWORD)(i + 2);
    if (path_count == PATHS) return 0;
    paths[path_count] = strdup(path);
    return paths[path_count] ? (DWORD)(path_count++ + 2) : 0;
}

// proc.c: 경로 번호 → 경로. 없으면 NULL
const char* nnix_pi_path_of(long number) {
    long i = number - 2;
    return i >= 0 && i < path_count ? paths[i] : NULL;
}

// 경로를 바꿀 수 없으면(너무 김) FR_INVALID_NAME으로 돌아간다
#define MAP(var, path)                              \
    char var##_buf[NNIX_PI_PATH_MAX];               \
    const char* var = nnix_pi_path(path, var##_buf); \
    if (!var) return FR_INVALID_NAME

static FRESULT result(int err) {
    switch (err) {
    case 0: return FR_OK;
    case ENOENT: return FR_NO_FILE;
    case ENOTDIR: return FR_NO_PATH;
    case EEXIST: return FR_EXIST;
    case EACCES:
    case EPERM:
    case EISDIR: return FR_DENIED;
    case EROFS: return FR_WRITE_PROTECTED;
    case EMFILE:
    case ENFILE: return FR_TOO_MANY_OPEN_FILES;
    case ENOMEM: return FR_NOT_ENOUGH_CORE;
    case ENAMETOOLONG:
    case EINVAL: return FR_INVALID_NAME;
    default: return FR_DISK_ERR;
    }
}

FRESULT f_mount(FATFS* fs, const TCHAR* path, BYTE opt) {
    (void)fs, (void)path, (void)opt;
    return FR_OK;
}

FRESULT f_open(FIL* fp, const TCHAR* path, BYTE mode) {
    MAP(p, path);
    int flags = (mode & FA_WRITE) ? ((mode & FA_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
    if (mode & FA_CREATE_ALWAYS) flags |= O_CREAT | O_TRUNC;
    else if (mode & FA_CREATE_NEW) flags |= O_CREAT | O_EXCL;
    else if (mode & FA_OPEN_ALWAYS) flags |= O_CREAT;
    int fd = open(p, flags | O_CLOEXEC, 0644);
    if (fd < 0) return result(errno);
    const char* how = (mode & FA_WRITE) ? ((mode & FA_READ) ? "r+b" : "wb") : "rb";
    // fdopen의 "wb"는 자르지 않는다(이미 open에서 정했다)
    FILE* f = fdopen(fd, how);
    if (!f) {
        int e = errno;
        close(fd);
        return result(e);
    }
    if ((mode & FA_OPEN_APPEND) == FA_OPEN_APPEND) fseeko(f, 0, SEEK_END);
    struct stat st;
    fp->fp = f;
    fp->obj.objsize = fstat(fd, &st) == 0 ? (FSIZE_t)st.st_size : 0;
    fp->obj.sclust = path_number(p);
    return FR_OK;
}

FRESULT f_close(FIL* fp) {
    if (!fp->fp) return FR_INVALID_OBJECT;
    int r = fclose(fp->fp);
    fp->fp = NULL;
    return r == 0 ? FR_OK : FR_DISK_ERR;
}

FRESULT f_read(FIL* fp, void* buff, UINT btr, UINT* br) {
    size_t n = fread(buff, 1, btr, fp->fp);
    if (br) *br = (UINT)n;
    return ferror(fp->fp) ? FR_DISK_ERR : FR_OK;
}

FRESULT f_write(FIL* fp, const void* buff, UINT btw, UINT* bw) {
    size_t n = fwrite(buff, 1, btw, fp->fp);
    if (bw) *bw = (UINT)n;
    return n == btw ? FR_OK : FR_DISK_ERR;
}

FRESULT f_lseek(FIL* fp, FSIZE_t ofs) {
    return fseeko(fp->fp, (off_t)ofs, SEEK_SET) == 0 ? FR_OK : result(errno);
}

FRESULT f_truncate(FIL* fp) {
    fflush(fp->fp);
    off_t at = ftello(fp->fp);
    return ftruncate(fileno(fp->fp), at) == 0 ? FR_OK : result(errno);
}

FRESULT f_sync(FIL* fp) {
    if (fflush(fp->fp) != 0) return FR_DISK_ERR;
    return fsync(fileno(fp->fp)) == 0 ? FR_OK : result(errno);
}

FSIZE_t f_tell(FIL* fp) {
    off_t at = ftello(fp->fp);
    return at < 0 ? 0 : (FSIZE_t)at;
}

FSIZE_t f_size(FIL* fp) {
    fflush(fp->fp);
    struct stat st;
    return fstat(fileno(fp->fp), &st) == 0 ? (FSIZE_t)st.st_size : 0;
}

int f_eof(FIL* fp) {
    return f_tell(fp) >= f_size(fp);
}

// 수정 시각을 FAT 날짜·시각 형식으로
static void fill(FILINFO* fno, const char* name, const struct stat* st) {
    fno->fsize = S_ISDIR(st->st_mode) ? 0 : (FSIZE_t)st->st_size;
    fno->fattrib = S_ISDIR(st->st_mode) ? AM_DIR : AM_ARC;
    struct tm tm;
    time_t t = st->st_mtime;
    if (localtime_r(&t, &tm)) {
        int year = tm.tm_year + 1900 - 1980;
        fno->fdate = (WORD)(((year < 0 ? 0 : year) << 9) | ((tm.tm_mon + 1) << 5) | tm.tm_mday);
        fno->ftime = (WORD)((tm.tm_hour << 11) | (tm.tm_min << 5) | (tm.tm_sec / 2));
    } else {
        fno->fdate = fno->ftime = 0;
    }
    strncpy(fno->fname, name, FF_LFN_BUF);
    fno->fname[FF_LFN_BUF] = '\0';
    fno->altname[0] = '\0';
}

// dir_posix.c
void* nnix_pi_opendir(const char* path);
void nnix_pi_closedir(void* dir);
void nnix_pi_rewinddir(void* dir);
int nnix_pi_readdir(void* dir, char* name, int size);

FRESULT f_opendir(DIR* dp, const TCHAR* path) {
    MAP(p, path);
    void* d = nnix_pi_opendir(p);
    if (!d) return result(errno);
    dp->dir = d;
    strcpy(dp->path, p);
    // 메뉴가 게임 폴더를 열어 얻은 번호를 실행할 때 넘긴다
    dp->obj.sclust = path_number(p);
    return FR_OK;
}

FRESULT f_closedir(DIR* dp) {
    nnix_pi_closedir(dp->dir);
    dp->dir = NULL;
    return FR_OK;
}

FRESULT f_readdir(DIR* dp, FILINFO* fno) {
    if (!fno) {
        nnix_pi_rewinddir(dp->dir);
        return FR_OK;
    }
    for (;;) {
        char name[FF_LFN_BUF + 1];
        int r = nnix_pi_readdir(dp->dir, name, sizeof name);
        if (r <= 0) {
            fno->fname[0] = '\0';
            return r < 0 ? result(-r) : FR_OK;
        }
        char full[NNIX_PI_PATH_MAX + FF_LFN_BUF + 2];
        snprintf(full, sizeof full, "%s/%s", dp->path, name);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        fill(fno, name, &st);
        return FR_OK;
    }
}

FRESULT f_stat(const TCHAR* path, FILINFO* fno) {
    MAP(p, path);
    struct stat st;
    if (stat(p, &st) != 0) return result(errno);
    if (fno) {
        const char* base = strrchr(p, '/');
        fill(fno, base ? base + 1 : p, &st);
    }
    return FR_OK;
}

FRESULT f_mkdir(const TCHAR* path) {
    MAP(p, path);
    return mkdir(p, 0755) == 0 ? FR_OK : result(errno);
}

FRESULT f_unlink(const TCHAR* path) {
    MAP(p, path);
    struct stat st;
    if (stat(p, &st) == 0 && S_ISDIR(st.st_mode)) return rmdir(p) == 0 ? FR_OK : result(errno);
    return unlink(p) == 0 ? FR_OK : result(errno);
}

FRESULT f_rename(const TCHAR* path_old, const TCHAR* path_new) {
    // FatFs는 대상이 있으면 FR_EXIST다(POSIX rename은 덮어쓴다)
    MAP(from, path_old);
    MAP(to, path_new);
    struct stat st;
    if (stat(to, &st) == 0) return FR_EXIST;
    return rename(from, to) == 0 ? FR_OK : result(errno);
}
