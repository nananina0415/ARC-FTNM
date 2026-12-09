#include <SDL3/SDL.h>
#include <dlfcn.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <ucontext.h>
#include <unistd.h>

#include "sys.h"
// 파이 모니터 스펙을 넣은 뒤 레터박스(LETTERBOX_*)를 읽는다
#include "nnix_pi_monitor.h"
#include "device/letterbox.h"

// 크래시 보고: 잘못된 메모리 접근 등으로 죽으면 PC와 프레임 체인(반환 주소)을 표준 오류에 적는다.
// 앱의 표준 오류는 NNIX 로그(/var/log/nnix.log)로 가고, 주소는 빌드 서버에서 nm으로 함수 이름을 찾는다.
static void crash_write_hex(const char *label, uintptr_t value)
{
    char buf[40];
    size_t n = 0;
    while (label[n] && n < 16) {
        buf[n] = label[n];
        ++n;
    }
    buf[n++] = '0';
    buf[n++] = 'x';
    for (int shift = 60; shift >= 0; shift -= 4) {
        buf[n++] = "0123456789abcdef"[(value >> shift) & 15];
    }
    buf[n++] = '\n';
    (void)!write(STDERR_FILENO, buf, n);
}

static void crash_handler(int sig, siginfo_t *info, void *context)
{
    const ucontext_t *uc = context;
    // 실행 파일은 PIE라 적재 위치를 함께 적는다(주소 - base = nm 주소)
    Dl_info self;
    if (dladdr((void *)crash_handler, &self)) {
        crash_write_hex("base ", (uintptr_t)self.dli_fbase);
    }
    crash_write_hex("signal ", (uintptr_t)sig);
    crash_write_hex("addr ", (uintptr_t)info->si_addr);
#ifdef __aarch64__
    crash_write_hex("pc ", uc->uc_mcontext.pc);
    crash_write_hex("lr ", uc->uc_mcontext.regs[30]);
    const uintptr_t *frame = (const uintptr_t *)uc->uc_mcontext.regs[29];
    for (int depth = 0; frame && depth < 32 && ((uintptr_t)frame & 7) == 0; ++depth) {
        crash_write_hex("ret ", frame[1]);
        const uintptr_t *next = (const uintptr_t *)frame[0];
        if (next <= frame) {
            break;
        }
        frame = next;
    }
#else
    (void)uc;
#endif
    signal(sig, SIG_DFL);
    raise(sig);
}

__attribute__((constructor(101))) static void install_crash_handler(void)
{
    // 스택이 넘쳐 죽을 때도 보고하도록 처리기는 별도 스택에서 돈다
    static char alt_stack[64 * 1024];
    const stack_t ss = { .ss_sp = alt_stack, .ss_size = sizeof alt_stack };
    sigaltstack(&ss, NULL);

    struct sigaction action = {0};
    action.sa_sigaction = crash_handler;
    action.sa_flags = SA_SIGINFO | SA_RESETHAND | SA_ONSTACK;
    sigemptyset(&action.sa_mask);
    sigaction(SIGSEGV, &action, NULL);
    sigaction(SIGBUS, &action, NULL);
    sigaction(SIGILL, &action, NULL);
    sigaction(SIGFPE, &action, NULL);
}

int __real_main(int argc, char **argv);
int __wrap_main(int argc, char **argv);
void __real_SDL_PumpEvents(void);
void __wrap_SDL_PumpEvents(void);
_Noreturn void __real_exit(int status);
_Noreturn void __wrap_exit(int status);
bool __real_SDL_GL_SwapWindow(SDL_Window *window);
bool __wrap_SDL_GL_SwapWindow(SDL_Window *window);

// NNIX on PI 런타임(nnix-on-pi/runtime/src/lib.rs). 런타임은 첫 화면이 나간 뒤부터 입력을 앱에 넘긴다
void nnix_pi_frame_shown(void);

// GPU(SDL KMSDRM) 빌드는 런타임 화면을 거치지 않으므로, 첫 화면 교체 뒤에 런타임에 알린다
bool __wrap_SDL_GL_SwapWindow(SDL_Window *window)
{
    static bool shown;
    bool ok = __real_SDL_GL_SwapWindow(window);
    if (ok && !shown) {
        shown = true;
        nnix_pi_frame_shown();
    }
    return ok;
}

// 눌린 키 상태와 이벤트 큐를 함께 갱신하는 정적 SDL3의 입력 함수다.
bool SDL_SendKeyboardKey(Uint64 timestamp, SDL_KeyboardID keyboard, int rawcode, SDL_Scancode key, bool down);

void __wrap_SDL_PumpEvents(void)
{
    enum {
        DEADZONE = 64,
        LEFT = JOY_BTN_M << 1,
        RIGHT = LEFT << 1,
        UP = RIGHT << 1,
        DOWN = UP << 1,
    };
    static const struct {
        uint32_t mask;
        SDL_Scancode key;
    } bindings[] = {
        {LEFT, SDL_SCANCODE_LEFT},
        {RIGHT, SDL_SCANCODE_RIGHT},
        {UP, SDL_SCANCODE_UP},
        {DOWN, SDL_SCANCODE_DOWN},
        // A: 사격·메뉴 확인, W·X: 폭탄, B: 스페셜(파워 서지)·메뉴 취소·대화 넘기기, C·D: 저속 이동, P: 일시정지·뒤로
        // 한 버튼이 여러 키를 함께 누를 수 있고, 여러 버튼을 한 키에 묶으면 그중 하나라도 눌려 있는 동안 키가 눌린다.
        // 메뉴 취소는 게임이 스페셜 키(C)도 취소로 받는다(events.c). 대화 중에는 게임이 스페셜을 쓰지 않는다
        {JOY_BTN_A, SDL_SCANCODE_Z},
        {JOY_BTN_W | JOY_BTN_X, SDL_SCANCODE_X},
        {JOY_BTN_B, SDL_SCANCODE_C},
        {JOY_BTN_B, SDL_SCANCODE_LCTRL},
        {JOY_BTN_C | JOY_BTN_D, SDL_SCANCODE_LSHIFT},
        {JOY_BTN_P, SDL_SCANCODE_ESCAPE},
    };
    static uint32_t previous;

    __real_SDL_PumpEvents();
    joystick_t input = {0};
    uint32_t state = 0;
    if (sys_input_joystick(0, &input) == 0) {
        state = input.buttons;
        if (input.axis_x < -DEADZONE) state |= LEFT;
        if (input.axis_x > DEADZONE) state |= RIGHT;
        if (input.axis_y < -DEADZONE) state |= UP;
        if (input.axis_y > DEADZONE) state |= DOWN;
    }

    const Uint64 timestamp = SDL_GetTicksNS();
    const uint32_t changed = state ^ previous;
    for (size_t i = 0; i < SDL_arraysize(bindings); ++i) {
        if (changed & bindings[i].mask) {
            SDL_SendKeyboardKey(timestamp, 0, 0, bindings[i].key, (state & bindings[i].mask) != 0);
        }
    }
    previous = state;
}

static int exit_status;
static bool returning_to_menu;

static void return_to_menu(void)
{
    returning_to_menu = true;
    fflush(NULL);
    sys_exit(exit_status);
}

_Noreturn void __wrap_exit(int status)
{
    // 메뉴 exec에 실패해 런타임이 exit를 부르면 정리 핸들러를 다시 돌리지 않는다.
    if (returning_to_menu) {
        _Exit(status);
    }
    exit_status = status;
    __real_exit(status);
}

// 게임 화면 맨 아래 왼쪽에 보이는 조작 안내. __wrap_SDL_PumpEvents의 버튼 배치와 맞춘다
#define CONTROLS_HINT "A 사격  B 스페셜·취소·대화넘김  W·X 폭탄  C·D 저속  P 일시정지"
int __wrap_main(int argc, char **argv)
{
    static char name[] = "taisei";
    static char *defaults[] = {name, NULL};
#ifdef NNIX_PI_KMSDRM
    const char *video_driver = "kmsdrm";
#else
    const char *video_driver = "dummy";
#endif

    // 640×480 화면 가장자리에서 그리지 않을 화소 수(왼쪽,위,오른쪽,아래). 타이세이는 그 안을 4:3 화면으로 쓴다
    char letterbox[64];
    snprintf(letterbox, sizeof letterbox, "%d,%d,%d,%d", LETTERBOX_LEFT, LETTERBOX_TOP, LETTERBOX_RIGHT,
             LETTERBOX_BOTTOM);

    // NNIX가 게임 폴더를 현재 디렉터리로 설정한다. musl과 SDL의 POSIX 파일·시간 API를 사용한다.
    // 타이세이가 SDL 메모리 콜백을 등록하기 전에는 libc로 설정을 전달한다.
    if (setenv(SDL_HINT_VIDEO_DRIVER, video_driver, 1) != 0 ||
        setenv(SDL_HINT_AUDIO_DRIVER, "alsa", 0) != 0 ||
        setenv(SDL_HINT_NO_SIGNAL_HANDLERS, "1", 1) != 0 ||
        setenv(SDL_HINT_PREFERRED_LOCALES, "ko_KR,en_US", 1) != 0 ||
        setenv("TAISEI_RES_PATH", "data", 1) != 0 ||
        setenv("TAISEI_STORAGE_PATH", "save", 1) != 0 ||
        setenv("TAISEI_CACHE_PATH", "save/cache", 1) != 0 ||
        setenv("TAISEI_CONTROLS_HINT", CONTROLS_HINT, 1) != 0 ||
        // 전체 화면을 설정의 해상도(vid_width×vid_height, 640×480)에 가장 가까운 HDMI 모드로 띄운다
        setenv("TAISEI_FULLSCREEN_EXCLUSIVE", "1", 1) != 0 ||
        // 모니터가 640×480을 4:3이 아닌 패널에 늘리므로 레터박스 안에만 그린다
        setenv("TAISEI_LETTERBOX", letterbox, 1) != 0 ||
        // 5초마다 한 바퀴의 구간별 시간(대기·로직·그리기·화면 표시)을 save/log.txt에 남긴다
        setenv("TAISEI_FRAME_STATS", "1", 0) != 0) {
        perror("taisei");
        sys_exit(EXIT_FAILURE);
    }

    // 게임의 저장·정리 핸들러가 끝난 뒤 exec로 메뉴를 연다.
    if (atexit(return_to_menu) != 0) {
        sys_exit(EXIT_FAILURE);
    }
    __wrap_exit(argc > 0 ? __real_main(argc, argv) : __real_main(1, defaults));
}
