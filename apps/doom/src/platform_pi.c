// 라즈베리 파이 네이티브 빌드(nnix-on-pi)의 파일 열기. 링크파일 인자(-iwad /doom/doom1.wad)처럼 "/"로 시작하는 경로는
// nnix SD 루트, 나머지는 게임 폴더 기준이므로 nnix-on-pi 런타임의 경로 변환을 거쳐 연다. 읽기·쓰기는 PureDOOM 기본 구현을 쓴다.

#include <stdio.h>
#include <sys/stat.h>
#include "PureDOOM.h"
#include "fatfs/ff.h"
#include "nnix_pi_video.h"

// main.c(DOOM_IMPLEMENT_FILE_IO)가 정의하는 PureDOOM 기본 구현
void doom_close_impl(void* handle);
int doom_read_impl(void* handle, void* buf, int count);
int doom_write_impl(void* handle, const void* buf, int count);
int doom_seek_impl(void* handle, int offset, doom_seek_t origin);
int doom_tell_impl(void* handle);
int doom_eof_impl(void* handle);

// nnix-on-pi 런타임: NNIX_TRACE가 있으면 표준 오류에 남긴다
void nnix_pi_trace(const char* message);

static void* open_nnix_path(const char* filename, const char* mode)
{
    char path[NNIX_PI_PATH_MAX] = "";
    FILE* file = nnix_pi_path(filename, path) ? fopen(path, mode) : NULL;
    // FatFs처럼 디렉터리는 파일로 열지 않는다. 빈 이름(설정 파일 이름이 비었을 때)은 게임 폴더가 된다
    struct stat status;
    if (file && fstat(fileno(file), &status) == 0 && S_ISDIR(status.st_mode))
    {
        fclose(file);
        file = NULL;
    }
    char line[2 * NNIX_PI_PATH_MAX + 32];
    snprintf(line, sizeof line, "둠 열기 %s (%s) %s → %s", filename, mode, path, file ? "열림" : "실패");
    nnix_pi_trace(line);
    return file;
}

// doom_init이 기본 구현을 채우기 전에 둔다. 런타임의 프레임 변환도 글자 상자와 같은 레터박스 안에 게임 화면을 늘이게 한다
__attribute__((constructor)) static void init_platform(void)
{
    doom_set_file_io(open_nnix_path, doom_close_impl, doom_read_impl, doom_write_impl, doom_seek_impl, doom_tell_impl,
                     doom_eof_impl);
    nnix_pi_video_letterbox(DOOM_LETTERBOX_LEFT, DOOM_LETTERBOX_TOP, DOOM_LETTERBOX_RIGHT, DOOM_LETTERBOX_BOTTOM);
}
