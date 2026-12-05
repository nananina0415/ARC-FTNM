#include <SDL.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <utime.h>

#include "mem.h"
#include "sys.h"

#define DIR FatFsDirectory
#include "fatfs/ff.h"
#undef DIR

enum { FIRST_FILE = 3, FILE_COUNT = 64, NNIX_PATH_MAX = 1024 };
static char app_directory[NNIX_PATH_MAX];
static struct {
    FIL *file;
    int flags;
} file_table[FILE_COUNT];

struct cdogs_directory {
    FatFsDirectory handle;
    struct dirent entry;
};

static int fat_error(FRESULT result)
{
    switch (result) {
    case FR_OK: return 0;
    case FR_NO_FILE:
    case FR_NO_PATH: errno = ENOENT; break;
    case FR_EXIST: errno = EEXIST; break;
    case FR_DENIED: errno = EACCES; break;
    case FR_WRITE_PROTECTED: errno = EROFS; break;
    case FR_INVALID_NAME: errno = EINVAL; break;
    case FR_NOT_ENOUGH_CORE: errno = ENOMEM; break;
    case FR_TOO_MANY_OPEN_FILES: errno = EMFILE; break;
    default: errno = EIO; break;
    }
    return -1;
}

static FIL *get_file(int descriptor)
{
    if (descriptor >= FIRST_FILE && descriptor < FILE_COUNT && file_table[descriptor].file)
        return file_table[descriptor].file;
    errno = EBADF;
    return NULL;
}

void *_sbrk(ptrdiff_t increment)
{
    static uintptr_t current;
    if (!current) {
        heap_init();
        current = HEAP_BLOCK_BASE;
    }

    uintptr_t previous = current;
    if (current > _heap_end ||
        (increment >= 0 && (uintptr_t)increment > _heap_end - current) ||
        (increment < 0 && (uintptr_t)(-(increment + 1)) + 1 > current - HEAP_BLOCK_BASE)) {
        errno = ENOMEM;
        return (void *)-1;
    }
    current += increment;
    return (void *)previous;
}

int _open(const char *path, int flags, ...)
{
    int descriptor = FIRST_FILE;
    while (descriptor < FILE_COUNT && file_table[descriptor].file)
        ++descriptor;
    if (descriptor == FILE_COUNT) {
        errno = EMFILE;
        return -1;
    }

    BYTE mode = 0;
    if ((flags & O_ACCMODE) != O_WRONLY)
        mode |= FA_READ;
    if ((flags & O_ACCMODE) != O_RDONLY)
        mode |= FA_WRITE;
    if ((flags & O_CREAT) && (flags & O_EXCL))
        mode |= FA_CREATE_NEW;
    else if ((flags & O_CREAT) && (flags & O_TRUNC))
        mode |= FA_CREATE_ALWAYS;
    else if (flags & O_CREAT)
        mode |= FA_OPEN_ALWAYS;

    FIL *file = malloc(sizeof(*file));
    if (!file)
        return -1;
    FRESULT result = f_open(file, path, mode);
    if (result == FR_OK && (flags & O_TRUNC) && !(flags & O_CREAT)) {
        result = f_truncate(file);
        if (result != FR_OK)
            f_close(file);
    }
    if (result != FR_OK) {
        free(file);
        return fat_error(result);
    }
    file_table[descriptor].file = file;
    file_table[descriptor].flags = flags;
    return descriptor;
}

int _close(int descriptor)
{
    if (descriptor >= 0 && descriptor < FIRST_FILE)
        return 0;
    FIL *file = get_file(descriptor);
    if (!file)
        return -1;
    FRESULT result = f_close(file);
    file_table[descriptor].file = NULL;
    free(file);
    return fat_error(result);
}

_READ_WRITE_RETURN_TYPE _read(int descriptor, void *buffer, size_t count)
{
    if (descriptor == STDIN_FILENO)
        return 0;
    FIL *file = get_file(descriptor);
    if (!file)
        return -1;
    UINT read_count;
    FRESULT result = f_read(file, buffer, count > INT_MAX ? INT_MAX : (UINT)count, &read_count);
    return result == FR_OK ? (_READ_WRITE_RETURN_TYPE)read_count : fat_error(result);
}

_READ_WRITE_RETURN_TYPE _write(int descriptor, const void *buffer, size_t count)
{
    if (descriptor == STDOUT_FILENO || descriptor == STDERR_FILENO)
        return sys_fwrite(descriptor, buffer, count);
    FIL *file = get_file(descriptor);
    if (!file)
        return -1;
    if (file_table[descriptor].flags & O_APPEND) {
        FRESULT result = f_lseek(file, f_size(file));
        if (result != FR_OK)
            return fat_error(result);
    }
    UINT written;
    FRESULT result = f_write(file, buffer, count > INT_MAX ? INT_MAX : (UINT)count, &written);
    if (result == FR_OK && !written && count) {
        errno = ENOSPC;
        return -1;
    }
    return result == FR_OK ? (_READ_WRITE_RETURN_TYPE)written : fat_error(result);
}

off_t _lseek(int descriptor, off_t offset, int whence)
{
    FIL *file = get_file(descriptor);
    if (!file)
        return -1;
    int64_t base;
    switch (whence) {
    case SEEK_SET: base = 0; break;
    case SEEK_CUR: base = f_tell(file); break;
    case SEEK_END: base = f_size(file); break;
    default: errno = EINVAL; return -1;
    }
    if (offset < -base || offset > (int64_t)((FSIZE_t)-1) - base) {
        errno = EINVAL;
        return -1;
    }
    FRESULT result = f_lseek(file, base + offset);
    return result == FR_OK ? (off_t)f_tell(file) : fat_error(result);
}

int _isatty(int descriptor)
{
    if (descriptor >= 0 && descriptor < FIRST_FILE)
        return 1;
    errno = ENOTTY;
    return 0;
}

int _fstat(int descriptor, struct stat *status)
{
    memset(status, 0, sizeof(*status));
    if (_isatty(descriptor)) {
        status->st_mode = S_IFCHR | 0666;
        return 0;
    }
    FIL *file = get_file(descriptor);
    if (!file)
        return -1;
    status->st_mode = S_IFREG | 0666;
    status->st_size = f_size(file);
    return 0;
}

int _stat(const char *path, struct stat *status)
{
    memset(status, 0, sizeof(*status));
    if (strcmp(path, "/") == 0) {
        status->st_mode = S_IFDIR | 0777;
        return 0;
    }
    FILINFO info;
    FRESULT result = f_stat(path, &info);
    if (result != FR_OK)
        return fat_error(result);
    status->st_mode = (info.fattrib & AM_DIR) ? S_IFDIR | 0777 : S_IFREG | 0666;
    status->st_size = info.fsize;
    return 0;
}

int lstat(const char *path, struct stat *status)
{
    return _stat(path, status);
}

int ftruncate(int descriptor, off_t length)
{
    FIL *file = get_file(descriptor);
    if (!file)
        return -1;
    FSIZE_t original = f_tell(file);
    if (_lseek(descriptor, length, SEEK_SET) < 0)
        return -1;
    FRESULT result = f_truncate(file);
    FRESULT restore = f_lseek(file, original > (FSIZE_t)length ? length : original);
    return fat_error(result != FR_OK ? result : restore);
}

int utime(const char *path, const struct utimbuf *times)
{
    (void)path;
    (void)times;
    errno = ENOSYS;
    return -1;
}

int symlink(const char *target, const char *path)
{
    (void)target;
    (void)path;
    errno = ENOTSUP;
    return -1;
}

int _unlink(const char *path)
{
    return fat_error(f_unlink(path));
}

int rename(const char *old_path, const char *new_path)
{
    return fat_error(f_rename(old_path, new_path));
}

int mkdir(const char *path, mode_t mode)
{
    (void)mode;
    if (strcmp(path, "/") == 0) {
        errno = EEXIST;
        return -1;
    }
    return fat_error(f_mkdir(path));
}

int access(const char *path, int mode)
{
    struct stat status;
    (void)mode;
    return _stat(path, &status);
}

char *getcwd(char *buffer, size_t size)
{
    if (!buffer || size <= strlen(app_directory)) {
        errno = ERANGE;
        return NULL;
    }
    if (!app_directory[0]) {
        errno = EIO;
        return NULL;
    }
    return strcpy(buffer, app_directory);
}

char *basename(char *path)
{
    static char dot[] = ".";
    if (!path || !*path)
        return dot;
    size_t length = strlen(path);
    while (length > 1 && path[length - 1] == '/')
        path[--length] = '\0';
    char *slash = strrchr(path, '/');
    return slash && slash[1] ? slash + 1 : path;
}

char *dirname(char *path)
{
    static char dot[] = ".";
    if (!path || !*path)
        return dot;
    size_t length = strlen(path);
    while (length > 1 && path[length - 1] == '/')
        path[--length] = '\0';
    char *slash = strrchr(path, '/');
    if (!slash)
        return dot;
    while (slash > path && slash[-1] == '/')
        --slash;
    if (slash == path)
        ++slash;
    *slash = '\0';
    return path;
}

char *realpath(const char *path, char *resolved)
{
    if (!path || !*path) {
        errno = ENOENT;
        return NULL;
    }
    char canonical[NNIX_PATH_MAX] = "/";
    if (*path != '/' && !getcwd(canonical, sizeof canonical))
        return NULL;
    size_t end = strlen(canonical);
    while (*path) {
        path += strspn(path, "/");
        size_t length = strcspn(path, "/");
        if (!length)
            break;
        if (length == 2 && path[0] == '.' && path[1] == '.') {
            while (end > 1 && canonical[end - 1] != '/')
                --end;
            if (end > 1)
                --end;
        } else if (length != 1 || *path != '.') {
            if (end + length + 1 >= sizeof(canonical)) {
                errno = ENAMETOOLONG;
                return NULL;
            }
            if (end > 1)
                canonical[end++] = '/';
            memcpy(canonical + end, path, length);
            end += length;
        }
        path += length;
    }
    canonical[end] = '\0';
    struct stat status;
    if (_stat(canonical, &status) < 0)
        return NULL;
    return resolved ? strcpy(resolved, canonical) : strdup(canonical);
}

DIR *opendir(const char *path)
{
    DIR *directory = malloc(sizeof(*directory));
    if (!directory)
        return NULL;
    FRESULT result = f_opendir(&directory->handle, path);
    if (result == FR_OK)
        return directory;
    free(directory);
    fat_error(result);
    return NULL;
}

struct dirent *readdir(DIR *directory)
{
    FILINFO info;
    FRESULT result = f_readdir(&directory->handle, &info);
    if (fat_error(result) < 0 || !info.fname[0])
        return NULL;
    strcpy(directory->entry.d_name, info.fname);
    return &directory->entry;
}

int closedir(DIR *directory)
{
    FRESULT result = f_closedir(&directory->handle);
    free(directory);
    return fat_error(result);
}

int _gettimeofday(struct timeval *time, void *zone)
{
    (void)zone;
    int seconds, microseconds;
    long result = sys_gettime(&seconds, &microseconds);
    if (result != 0)
        return -1;
    time->tv_sec = seconds;
    time->tv_usec = microseconds;
    return 0;
}

void _exit(int status)
{
    sys_exit(status);
}

void _Exit(int status)
{
    sys_exit(status);
}

void _crt_exit(long status)
{
    exit((int)status);
}

extern int __real_main(int argc, char **argv);

int __wrap_main(int argc, char **argv)
{
    static char name[] = "cdogs";
    static char *defaults[] = { name, NULL };
    kernel_init_fs();
    // 에셋 경로를 조합할 때마다 FAT 디렉터리를 읽지 않도록 작업 디렉터리를 한 번 구한다.
    if (f_getcwd(app_directory, sizeof app_directory) == FR_OK) {
        if (strcmp(app_directory, "/") == 0 && f_chdir("/cdogs") == FR_OK)
            strcpy(app_directory, "/cdogs");
        setenv("XDG_CONFIG_HOME", app_directory, 1);
    }
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    SDL_SetHint(SDL_HINT_AUDIODRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    return argc > 0 ? __real_main(argc, argv) : __real_main(1, defaults);
}
