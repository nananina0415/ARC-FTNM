#define DOOM_IMPLEMENT_MALLOC
#define DOOM_IMPLEMENT_FILE_IO
#define DOOM_IMPLEMENT_EXIT
#define DOOM_IMPLEMENTATION
#include "PureDOOM.h"

#include <string.h>
#include "syscall.h"
#include "sys.h"
#include "device/audio.h"
#include "device/usb.h"
#include "panel_input.h"

// 커널 라이브러리를 직접 호출한다. 주석의 FPGA_TRAP 코드는 상주 OS에 TRAP으로 요청하던 코드다.
// #define FPGA_TRAP(ystr, zstr) \
//     __asm__ volatile("TRAP 1," ystr "," zstr : "+r"(r255) : : "memory")

/* getenv: libc getenv()는 항상 NULL 반환.
 * HOME이 NULL이면 doomrc 읽기 실패 → I_Error → g_exit=1. "."로 오버라이드. */
static char* cb_getenv(const char* var) {
    if (var[0]=='H'&&var[1]=='O'&&var[2]=='M'&&var[3]=='E'&&var[4]=='\0') return ".";
    return (void*)0;
}

/* print: 시작 과정(doom_init) 동안의 출력만 SD의 DOOM.LOG에 남기고, 그 뒤 출력은 버린다.
 * 폴트로 멈춰도 그때까지의 내용이 남도록 줄마다 열고 덧붙여 쓴 뒤 닫는다. */
#define DOOM_LOG "doom.log"
static int log_open = 0;  // 1: 시작 과정 중. DOOM.LOG에 기록한다

static void cb_print(const char* str) {
    if (!log_open) return;
    long h = sys_fopen(2 /* a */, DOOM_LOG);
    if (h < 0) return;
    sys_fwrite((int)h, str, (long)strlen(str));
    sys_fclose((int)h);
}

static void log_start(void) {
    long h = sys_fopen(1 /* w */, DOOM_LOG);  // 이전 실행의 기록을 지운다
    if (h < 0) return;
    sys_fclose((int)h);
    log_open = 1;
}

/* gettime: 커널이 FPGA 타이머(블록 34)의 부팅 이후 경과 시간을 돌려준다. */
static void cb_gettime(int* sec, int* usec) {
    sys_gettime(sec, usec);
}

/* 사운드 이펙트: DOOM 내부 믹서 버퍼를 FPGA 오디오 믹서 DMA로 전달 */
static void do_audio(void)
{
    int16_t* buf = doom_get_sound_buffer();  // 버퍼 크기는 AUDIO_BUF_BYTES로 고정
    // struct { long buf; long len; } a = { (long)buf, AUDIO_BUF_BYTES };
    // register long r255 __asm__("$255") = (long)&a;
    // FPGA_TRAP(SC_AUDIO_WRITE, "0");
    sys_audio_write(buf, AUDIO_BUF_BYTES);
}

/* 음악: doom_tick_midi() 반환값(MIDI 단문 메시지 status | d1<<8 | d2<<16)을 커널 MIDI 신디사이저로 전달.
 * 커널이 GENMIDI 악기로 OPL3 레지스터 쓰기로 바꾼다.
 * 140Hz 기준이나 게임 루프(35Hz)에서 드레인하므로 한 번에 여러 이벤트 처리. */
static void do_music(void)
{
    uint32_t msg;
    while ((msg = doom_tick_midi())) {
        // register long r255 __asm__("$255") = (long)msg;
        // FPGA_TRAP(SC_MIDI_WRITE, "0");
        sys_midi_write(msg);
    }
}

static void doom_input(void)
{
    joystick_t joystick;
    uint32_t input = 0;
    if (usb_joystick(&joystick) == 0)
    {
        input = joystick.buttons & ((PANEL_Z << 1) - 1);
        if (joystick.buttons & JOY_BTN_M) input |= PANEL_M;
        if (joystick.buttons & JOY_BTN_P) input |= PANEL_P;
        if (joystick.axis_x < 0) input |= PANEL_STICK_LEFT;
        if (joystick.axis_x > 0) input |= PANEL_STICK_RIGHT;
        if (joystick.axis_y < 0) input |= PANEL_STICK_UP;
        if (joystick.axis_y > 0) input |= PANEL_STICK_DOWN;
    }
    Panel_Update(input, 0);
}

int main(int argc, char** argv)
{
    doom_set_print(cb_print);
    doom_set_getenv(cb_getenv);
    doom_set_gettime(cb_gettime);
    log_start();

    doom_set_default_int("key_strafeleft",  DOOM_KEY_A);
    doom_set_default_int("key_straferight", DOOM_KEY_D);
    doom_set_default_int("mouse_move",      0);

    doom_init(argc, argv, DOOM_FLAG_HIDE_MOUSE_OPTIONS);
    log_open = 0;  // 시작 과정이 끝났다. 이후 출력은 버린다

    /* 음악 악기: WAD의 GENMIDI lump(OPL 악기 정의)를 커널 MIDI 신디사이저에 넘긴다 */
    int genmidi = W_CheckNumForName("GENMIDI");
    if (genmidi >= 0)
        sys_midi_patches(W_CacheLumpNum(genmidi, PU_STATIC), W_LumpLength(genmidi));

    while (1)
    {
        doom_input();

        doom_update();
        
        do_audio();
        do_music();
        // register long r255 __asm__("$255") = (long)doom_get_framebuffer(3 /* RGB */);
        // FPGA_TRAP(SC_VIDEO_PRESENT, SCO_VIDEO_HDMI);
        sys_video_present(1 /* SCO_VIDEO_HDMI */, doom_get_framebuffer(3 /* RGB */));
    }

    return 0;
}
