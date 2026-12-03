#define DOOM_IMPLEMENT_MALLOC
#define DOOM_IMPLEMENT_FILE_IO
#define DOOM_IMPLEMENT_EXIT
#define DOOM_IMPLEMENTATION
#include "PureDOOM.h"

#include <string.h>
#include "syscall.h"
#include "sys.h"
#include "device/audio.h"
#include "device/frame.h"
#include "device/render.h"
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
 * PureDOOM의 MUS 재생은 140 Hz 틱 단위다. doom_tick_midi()는 그 틱의 이벤트를 하나씩 내고, 0을 내는 호출이 틱 하나를 지나간다.
 * 게임 루프 한 바퀴의 길이가 일정하지 않으므로 지난 호출 뒤 흐른 시간(타이머)만큼 틱을 진행한다. */
#define MIDI_TICK_HZ    140
#define MIDI_MAX_TICKS  35  // 한 번에 따라잡는 최대 틱 수(0.25초). 로딩처럼 오래 멈춘 뒤 음이 한꺼번에 몰리지 않게 한다

static long midi_last_us = -1;  // 마지막 호출 시각(µs)
static long midi_due;           // 아직 진행하지 않은 시간 × MIDI_TICK_HZ (µs·Hz, 1000000이 틱 하나)

static void do_music(void)
{
    int sec, usec;
    sys_gettime(&sec, &usec);
    long now = (long)sec * 1000000 + usec;
    if (midi_last_us < 0)
        midi_last_us = now;
    midi_due += (now - midi_last_us) * MIDI_TICK_HZ;
    midi_last_us = now;

    long ticks = midi_due / 1000000;
    midi_due -= ticks * 1000000;
    if (ticks > MIDI_MAX_TICKS)
        ticks = MIDI_MAX_TICKS;
    while (ticks-- > 0) {
        uint32_t msg;
        while ((msg = doom_tick_midi()))
            sys_midi_write(msg);
    }
}

/* 렌더 가속기(device/render.h): 기둥·span·어둡게 하기를 FPGA가 프레임 변환기 원본 창에 그린다.
 * 가속기가 받지 못하는 명령(colormap 표 밖, DDR 밖의 원본)은 -1을 돌려 PureDOOM이 CPU로 그린다. */
#define RENDER_RAM_LIMIT (1UL << 30)  // 가속기가 읽는 DDR 주소 범위
static render_regs_t* g_render;
static const unsigned char* g_colormaps;  // doom_init 뒤에 정한다. 그 전에는 모든 명령을 CPU로 그린다

/* colormap 표 안의 번호. 표 밖이면 -1 */
static int render_map(const unsigned char* colormap)
{
    unsigned long offset = (unsigned long)(colormap - g_colormaps);
    if (!g_colormaps || (offset & 255) || offset >= RENDER_COLORMAPS * 256)
        return -1;
    return (int)(offset >> 8);
}

static int render_column_cb(const unsigned char* source, int dest, int count, const unsigned char* colormap,
                            unsigned int frac, unsigned int step)
{
    int map = render_map(colormap);
    if (map < 0 || count > 255 || (unsigned long)source >= RENDER_RAM_LIMIT)
        return -1;
    render_column(g_render, source, (unsigned)dest, (unsigned)count, (unsigned)map, frac, step);
    return 0;
}

static int render_span_cb(const unsigned char* flat, int dest, int count, const unsigned char* colormap,
                          unsigned int xfrac, unsigned int yfrac, unsigned int xstep, unsigned int ystep)
{
    int map = render_map(colormap);
    if (map < 0 || count > 511 || (unsigned long)flat >= RENDER_RAM_LIMIT)
        return -1;
    render_span(g_render, flat, (unsigned)dest, (unsigned)count, (unsigned)map, xfrac, yfrac, xstep, ystep);
    return 0;
}

static int render_darken_cb(int top, const unsigned char* colormap)
{
    int map = render_map(colormap);
    if (map < 0)
        return -1;
    render_darken(g_render, (unsigned)top, (unsigned)map);
    return 0;
}

static void render_wait_cb(void)
{
    render_wait(g_render);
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

/* 화면 출력: 프레임 변환기가 있으면 둠의 8비트 화면을 변환기 원본 창에 두고, 팔레트 변환·확대·화면 전환을 변환기에 맡긴다.
 * CPU는 글자 상자만 다음 출력 버퍼에 그리고 마스크 창에 표시한다. 변환기가 없으면 doom_get_framebuffer의 RGB 화면을 낸다. */
static unsigned char* g_mask = 0;  // 변환기 글자 마스크 창. 0이면 변환기 없음

#ifdef DOOM_USE_VGA_SIZE
/* FPS: 내보낸 화면 수를 1초마다 세어 소수 첫째 자리까지 오른쪽 위에 글자 상자로 보인다.
 * 글자 상자는 D_Display가 프레임마다 지우므로 내보내기 직전에 넣는다. */
#define FPS_MARGIN 4  // 그림 오른쪽 위 모서리에서 떨어진 화소
static unsigned long fps_start_us;
static unsigned long fps_frames;
static doom_char_t fps_text[16] = { 'F', 'P', 'S', ' ', '-', '-', 0 };

static void fps_push(void)
{
    int sec, usec;
    sys_gettime(&sec, &usec);
    unsigned long now = (unsigned long)sec * 1000000 + (unsigned)usec;
    if (!fps_start_us)
        fps_start_us = now;
    fps_frames++;
    unsigned long elapsed = now - fps_start_us;
    if (elapsed >= 1000000)
    {
        unsigned long tenths = (fps_frames * 10000000UL + elapsed / 2) / elapsed;
        char line[16];
        int n = sprintf(line, "FPS %lu.%lu", tenths / 10, tenths % 10);
        for (int i = 0; i <= n; i++)
            fps_text[i] = (doom_char_t)line[i];
        fps_frames = 0;
        fps_start_us = now;
    }
    int cells = 0;
    while (fps_text[cells])
        cells++;
    doom_textbox_t box = {
        fps_text,
        DOOM_FRAMEBUFFER_WIDTH - DOOM_LETTERBOX_RIGHT - cells * DOOM_TEXT_CELL_WIDTH - FPS_MARGIN,
        DOOM_LETTERBOX_TOP + FPS_MARGIN,
        cells,
        1,
    };
    doom_push_textbox(&box);
}
#endif

static void present(void)
{
#ifdef DOOM_USE_VGA_SIZE
    fps_push();
#endif
    if (!g_mask)
    {
        // register long r255 __asm__("$255") = (long)doom_get_framebuffer(3 /* RGB */);
        // FPGA_TRAP(SC_VIDEO_PRESENT, SCO_VIDEO_HDMI);
        sys_video_present(1 /* SCO_VIDEO_HDMI */, doom_get_framebuffer(3 /* RGB */));
        return;
    }
    void* rgb;
    sys_video_indexed_target(&rgb);
    doom_draw_text_boxes((unsigned char*)rgb, g_mask, FRAME_MASK_STRIDE);
    doom_draw_crosshair(1);
    sys_video_indexed_present(doom_get_screen_palette());
    doom_draw_crosshair(0);
}

/* 게임 진행: 지난 회차 뒤 흐른 시간(1/35초 tic 수)만큼 tic을 돌리고 화면은 한 번 그린다.
 * 게임 속도가 실제 시간과 같고, 회차가 1/35초보다 길면 한 화면 사이에 tic이 여러 개 진행된다.
 * 새 tic이 아직 지나지 않았으면 지날 때까지 기다린다. 한 번에 따라잡는 tic은 MAX_CATCHUP_TICS까지다.
 * D_DoomLoop(singletics)의 tic 하나 처리 순서를 그대로 쓴다. */
#define MAX_CATCHUP_TICS 4  // 로딩처럼 오래 멈춘 뒤 게임이 한꺼번에 몰려 진행되지 않게 한다
static int last_tic = -1;   // 마지막으로 진행한 시각(I_GetTime). 화면 전환 중에는 따라잡지 않는다

static void update(void)
{
    if (is_wiping_screen)
    {
        D_UpdateWipe();
        last_tic = I_GetTime();
        return;
    }
    int now = I_GetTime();
    if (last_tic < 0)
        last_tic = now - 1;
    while (now == last_tic)
        now = I_GetTime();
    int tics = now - last_tic;
    if (tics > MAX_CATCHUP_TICS)
        tics = MAX_CATCHUP_TICS;
    last_tic = now;

    I_StartFrame();
    while (tics-- > 0)
    {
        I_StartTic();
        D_ProcessEvents();
        G_BuildTiccmd(&netcmds[consoleplayer][maketic % BACKUPTICS]);
        if (advancedemo)
            D_DoAdvanceDemo();
        M_Ticker();
        G_Ticker();
        gametic++;
        maketic++;
    }
    S_UpdateSounds(players[consoleplayer].mo);
    D_Display();
}

int main(int argc, char** argv)
{
    doom_set_print(cb_print);
    doom_set_getenv(cb_getenv);
    doom_set_gettime(cb_gettime);
    log_start();

    void* screen;
    void* mask;
    if (sys_video_indexed_open(&screen, &mask) == 0)
    {
        doom_set_screen((unsigned char*)screen);
        g_mask = (unsigned char*)mask;

        /* 가속기는 변환기 원본 창에 그리므로 원본 창을 화면으로 쓸 때만 붙인다 */
        void* regs;
        if (sys_render_open(&regs) == 0)
        {
            static const doom_render_funcs_t funcs = { render_column_cb, render_span_cb, render_darken_cb, render_wait_cb };
            g_render = (render_regs_t*)regs;
            doom_set_render_funcs(&funcs);
        }
    }

    doom_set_default_int("key_strafeleft",  DOOM_KEY_A);
    doom_set_default_int("key_straferight", DOOM_KEY_D);
    doom_set_default_int("mouse_move",      0);

    doom_init(argc, argv, DOOM_FLAG_HIDE_MOUSE_OPTIONS);
    log_open = 0;  // 시작 과정이 끝났다. 이후 출력은 버린다
    if (g_render)
    {
        render_load_colormaps(g_render, doom_get_colormaps());
        g_colormaps = doom_get_colormaps();
    }

    /* 음악 악기: WAD의 GENMIDI lump(OPL 악기 정의)를 커널 MIDI 신디사이저에 넘긴다 */
    int genmidi = W_CheckNumForName("GENMIDI");
    if (genmidi >= 0)
        sys_midi_patches(W_CacheLumpNum(genmidi, PU_STATIC), W_LumpLength(genmidi));

    while (1)
    {
        doom_input();

        update();

        // DOOM_MUTE_SFX로 빌드하면 효과음 버퍼를 믹서에 보내지 않는다(음악만 들어 보는 시험용)
#ifndef DOOM_MUTE_SFX
        do_audio();
#endif
        do_music();
        present();
    }

    return 0;
}
