#ifndef MMIX_SIM
#include "../kernel/sys.h"
#endif

// crt0.s 정의 전역 (BSS). 여기서 채운 후 crt0.s가 main에 전달
long  _crt_argc = 0;
long  _crt_argv = 0;  // char** 를 long으로 보관

// crt0.s가 보존한 실행 위치. 상위 32비트는 디렉토리, 하위 32비트는 링크파일 클러스터다.
extern unsigned long _launch_location;

static char     _link_buf[256];
static char*    _argv[17];  // argv[0..15] + NULL sentinel

void _args_init(void) {
    unsigned long location = _launch_location;
    unsigned int link_cluster = (unsigned int)location;
#ifndef MMIX_SIM
    kernel_set_app_dir(location >> 32);
#endif
    if (link_cluster == 0) {
        _crt_argc = 0;
        _crt_argv = 0;
        return;
    }

#ifdef MMIX_SIM
    long br = -1;  // mmixware 시뮬레이터에는 링크파일이 없다
#else
    long br = sys_link_read(_link_buf, 255, link_cluster);
#endif
    if (br <= 0) {
        _crt_argc = 0;
        _crt_argv = 0;
        return;
    }
    _link_buf[br] = '\0';

    // 링크파일 형식: "exe_name arg1 arg2 ..."
    // 토큰 전체를 argv[]에 담음 (argv[0] = exe 이름)
    int argc = 0;
    char* p = _link_buf;
    while (*p && argc < 16) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (!*p) break;
        _argv[argc++] = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
        if (*p) *p++ = '\0';
    }
    _argv[argc] = (char*)0;

    _crt_argc = (long)argc;
    _crt_argv = (long)_argv;
}
