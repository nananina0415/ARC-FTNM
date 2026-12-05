// 실행 흐름: 앱 실행(kernel_exec_app, sys_execve)은 프로세스를 그 실행 파일로 바꾸고(exec), 끝(sys_exit, kernel_crash)은
// SD 루트의 메뉴(nnix.os)로 바꾼다. 게임 폴더의 앱은 그 폴더를 현재 디렉터리로 삼아 실행한다.
// 크래시 횟수·원인은 환경 변수 NNIX_CRASH_COUNT·NNIX_CRASH_CAUSE로 넘기고, 시작할 때 _crash_count·_crash_cause에 둔다
// (FPGA에서는 crt0.s가 로더의 레지스터를 받아 둔다).

#include "fatfs/ff.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MENU "/nnix.os"
#define LINK_CONTENT 256
#define MAX_ARGS 16

long _crash_count;
long _crash_cause;

// ff_posix.c: f_open·f_opendir이 obj.sclust에 넣은 경로 번호 → 경로
const char* nnix_pi_path_of(long number);
// 런타임(Rust): 화면·소리 장치를 놓는다
void nnix_pi_shutdown(void);
// 런타임(Rust, trace.rs): NNIX_TRACE가 있으면 표준 오류에 남긴다
void nnix_pi_trace(const char* message);

__attribute__((constructor)) static void read_crash_state(void) {
    const char* c = getenv("NNIX_CRASH_COUNT");
    const char* r = getenv("NNIX_CRASH_CAUSE");
    _crash_count = c ? strtol(c, NULL, 10) : 0;
    _crash_cause = r ? strtol(r, NULL, 10) : 0;
    nnix_pi_trace("시작");
}

void kernel_init_fs(void) {}

int proc_folder_apps_supported(void) {
    return 1;
}

// 현재 디렉터리를 바꾸는 일은 kernel_exec_app이 실행 전에 한다
void kernel_set_app_dir(uint32_t directory_cluster) {
    (void)directory_cluster;
}

// 파일 시스템 경로 exe를 argv로, directory(NULL이면 SD 루트)를 현재 디렉터리로 실행한다. 성공하면 돌아오지 않는다
static long run(const char* exe, char* const argv[], const char* directory, long crash_count, long crash_cause) {
    if (chdir(directory ? directory : nnix_pi_root()) != 0) {
        perror(directory);
        return -1;
    }
    char count[24], cause[24];
    snprintf(count, sizeof count, "%ld", crash_count);
    snprintf(cause, sizeof cause, "%ld", crash_cause);
    setenv("NNIX_CRASH_COUNT", count, 1);
    setenv("NNIX_CRASH_CAUSE", cause, 1);
    char line[NNIX_PI_PATH_MAX * 2 + 64];
    snprintf(line, sizeof line, "실행 %s (argv[1] %s, 폴더 %s)", exe, argv[0] && argv[1] ? argv[1] : "-",
             directory ? directory : nnix_pi_root());
    nnix_pi_trace(line);
    fflush(NULL);
    nnix_pi_shutdown();
    execv(exe, argv);
    perror(exe);
    return -1;
}

// nnix 경로 path를 실행한다. argv[0]은 실행 파일 이름
static long run_path(const char* path, const char* directory, long crash_count, long crash_cause) {
    char exe[NNIX_PI_PATH_MAX];
    if (!nnix_pi_path(path, exe)) return -1;
    const char* name = strrchr(exe, '/');
    char* argv[] = {(char*)(name ? name + 1 : exe), NULL};
    return run(exe, argv, directory, crash_count, crash_cause);
}

long kernel_exec_app(const char* path, uint32_t link_cluster, uint32_t directory_cluster) {
    char exe[NNIX_PI_PATH_MAX];
    if (!nnix_pi_path(path, exe)) return -1;
    const char* directory = directory_cluster ? nnix_pi_path_of(directory_cluster) : NULL;
    if (directory_cluster && !directory) return -1;
    const char* link = link_cluster ? nnix_pi_path_of(link_cluster) : NULL;
    if (!link) return run_path(path, directory, 0, 0);

    // 링크파일: 첫 단어가 실행 파일(메뉴가 path로 풀어 넘긴다), 나머지가 인자
    static char text[LINK_CONTENT];
    FILE* f = fopen(link, "rb");
    size_t n = f ? fread(text, 1, LINK_CONTENT - 1, f) : 0;
    if (f) fclose(f);
    text[n] = '\0';
    char* argv[MAX_ARGS + 1];
    int argc = 0;
    for (char* p = strtok(text, " \t\r\n"); p && argc < MAX_ARGS; p = strtok(NULL, " \t\r\n")) argv[argc++] = p;
    if (argc == 0) return -1;
    argv[argc] = NULL;
    return run(exe, argv, directory, 0, 0);
}

// 앱이 부르는 실행은 현재 디렉터리를 그대로 둔다
long sys_execve(const char* path) {
    char cwd[NNIX_PI_PATH_MAX];
    if (!getcwd(cwd, sizeof cwd)) return -1;
    return run_path(path, cwd, 0, 0);
}

// 링크파일 내용은 실행할 때 argv로 넘기므로 따로 읽을 일이 없다
long sys_link_read(char* buf, long size, long cluster) {
    (void)buf, (void)size, (void)cluster;
    return -1;
}

void sys_exit(int status) {
    run_path(MENU, NULL, 0, 0);
    exit(status);
}

// 연속 두 번째 크래시면 프로세스를 끝낸다(자동 시작 스크립트가 메뉴를 새로 띄운다). FPGA에서는 꺼짐이다
void kernel_crash(long cause) {
    if (_crash_count >= 1) exit(1);
    run_path(MENU, NULL, _crash_count + 1, cause);
    exit(1);
}
