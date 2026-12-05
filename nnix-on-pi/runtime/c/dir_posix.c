// 디렉터리 읽기. FatFs 호환층의 DIR이 POSIX DIR(dirent.h)과 이름이 같아, ff.h를 쓰지 않는 이 파일에 둔다.

#include <dirent.h>
#include <errno.h>
#include <string.h>

void* nnix_pi_opendir(const char* path) {
    return opendir(path);
}

void nnix_pi_closedir(void* dir) {
    if (dir) closedir((DIR*)dir);
}

void nnix_pi_rewinddir(void* dir) {
    rewinddir((DIR*)dir);
}

// 다음 이름("."·".." 제외)을 name(size바이트)에 넣고 1, 끝이면 0, 오류면 -errno
int nnix_pi_readdir(void* dir, char* name, int size) {
    for (;;) {
        errno = 0;
        struct dirent* e = readdir((DIR*)dir);
        if (!e) return errno ? -errno : 0;
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        strncpy(name, e->d_name, (size_t)size - 1);
        name[size - 1] = '\0';
        return 1;
    }
}
