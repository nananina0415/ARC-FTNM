#if defined(WIN32)
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include "v_text.h"
#include "DOOM.h"

#include "d_main.h"
#include "doomdef.h"
#include "doomtype.h"
#include "i_system.h"
#include "m_argv.h"
#include "m_misc.h"


extern byte* screens[5];
extern unsigned char screen_palette[256 * 3];
extern doom_boolean is_wiping_screen;
extern default_t defaults[];
extern int numdefaults;
extern signed short mixbuffer[2048];


static unsigned char* screen_buffer = 0;
#if DOOM_PICTURE_HEIGHT <= 0 || DOOM_LETTERBOX_LEFT + DOOM_LETTERBOX_RIGHT >= DOOM_FRAMEBUFFER_WIDTH
#error "DOOM_LETTERBOX_*가 프레임버퍼를 모두 덮는다"
#endif

// DOOM_DOUBLE_BUFFER: 호출마다 다른 버퍼를 돌려줘 직전 프레임을 읽는 동안 덮어쓰지 않는다
#ifdef DOOM_DOUBLE_BUFFER
#define FINAL_SCREEN_BUFFER_COUNT 2
#else
#define FINAL_SCREEN_BUFFER_COUNT 1
#endif
static unsigned char* final_screen_buffers[FINAL_SCREEN_BUFFER_COUNT] = { 0 };
// 최종 화면 버퍼 주소 정렬(바이트). DMA로 프레임을 읽는 출력 장치(예: 32바이트 beat로 읽는 FPGA HDMI)가 그대로 쓸 수 있게 맞춘다
#ifndef DOOM_FRAMEBUFFER_ALIGN
#define DOOM_FRAMEBUFFER_ALIGN 32
#endif
static int final_screen_index = 0;
static int last_update_time = 0;
static int button_states[3] = { 0 };
static char itoa_buf[20];


char error_buf[260];
int doom_flags = 0;
doom_print_fn doom_print = 0;
doom_malloc_fn doom_malloc = 0;
doom_free_fn doom_free = 0;
doom_open_fn doom_open = 0;
doom_close_fn doom_close = 0;
doom_read_fn doom_read = 0;
doom_write_fn doom_write = 0;
doom_seek_fn doom_seek = 0;
doom_tell_fn doom_tell = 0;
doom_eof_fn doom_eof = 0;
doom_gettime_fn doom_gettime = 0;
doom_exit_fn doom_exit = 0;
doom_getenv_fn doom_getenv = 0;
unsigned char* doom_screen = 0;  // doom_set_screen: I_InitGraphics가 screens[0]으로 쓴다

// 조준점이 덮는 화소 8개의 화면 위치. 조준점을 그릴 상태가 아니면 0을 돌려준다
#define CROSSHAIR_PIXELS 8
// doom_draw_crosshair가 그린 위치와 덮기 전 화소
static int crosshair_at[CROSSHAIR_PIXELS];
static unsigned char crosshair_saved[CROSSHAIR_PIXELS];
static int crosshair_drawn = 0;
static int crosshair_pixels(int* offsets)
{
    extern doom_boolean menuactive;
    extern gamestate_t gamestate;
    extern doom_boolean automapactive;
    extern int crosshair;
    extern int setblocks;

    if (!crosshair || menuactive || gamestate != GS_LEVEL || automapactive)
        return 0;
    int y = setblocks == 11 ? SCREENHEIGHT / 2 + 8 : SCREENHEIGHT / 2 - 8;
    int n = 0;
    for (int i = 0; i < 2; ++i)
    {
        offsets[n++] = SCREENWIDTH / 2 - 2 - i + y * SCREENWIDTH;
        offsets[n++] = SCREENWIDTH / 2 + 2 + i + y * SCREENWIDTH;
    }
    for (int i = 0; i < 2; ++i)
    {
        offsets[n++] = SCREENWIDTH / 2 + (y - 2 - i) * SCREENWIDTH;
        offsets[n++] = SCREENWIDTH / 2 + (y + 2 + i) * SCREENWIDTH;
    }
    return n;
}


void D_DoomLoop(void);
void D_UpdateWipe(void);
void I_UpdateSound();
unsigned long I_TickSong();


#if defined(DOOM_IMPLEMENT_PRINT)
#include <stdio.h>
static void doom_print_impl(const char* str)
{
    printf("%s", str);
}
#else
static void doom_print_impl(const char* str) {}
#endif

#if defined(DOOM_IMPLEMENT_MALLOC)
#include <stdlib.h>
static void* doom_malloc_impl(int size)
{
    return malloc((size_t)size);
}
static void doom_free_impl(void* ptr)
{
    free(ptr);
}
#else
static void* doom_malloc_impl(int size) { return 0; }
static void doom_free_impl(void* ptr) {}
#endif


#if defined(DOOM_IMPLEMENT_FILE_IO)
#include <stdio.h>
void* doom_open_impl(const char* filename, const char* mode)
{
    return fopen(filename, mode);
}
void doom_close_impl(void* handle)
{
    fclose(handle);
}
int doom_read_impl(void* handle, void *buf, int count)
{
    return (int)fread(buf, 1, count, handle);
}
int doom_write_impl(void* handle, const void *buf, int count)
{
    return (int)fwrite(buf, 1, count, handle);
}
int doom_seek_impl(void* handle, int offset, doom_seek_t origin)
{
    return fseek(handle, offset, origin);
}
int doom_tell_impl(void* handle)
{
    return (int)ftell(handle);
}
int doom_eof_impl(void* handle)
{
    return feof(handle);
}
#else
void* doom_open_impl(const char* filename, const char* mode)
{
    return 0;
}
void doom_close_impl(void* handle) {}
int doom_read_impl(void* handle, void *buf, int count)
{
    return -1;
}
int doom_write_impl(void* handle, const void *buf, int count)
{
    return -1;
}
int doom_seek_impl(void* handle, int offset, doom_seek_t origin)
{
    return -1;
}
int doom_tell_impl(void* handle)
{
    return -1;
}
int doom_eof_impl(void* handle)
{
    return 1;
}
#endif


#if defined(DOOM_IMPLEMENT_GETTIME)
#if defined(WIN32)
#include <winsock.h>
#else
#include <sys/time.h>
#endif
void doom_gettime_impl(int* sec, int* usec)
{
#if defined(WIN32)
    static const unsigned long long EPOCH = ((unsigned long long)116444736000000000ULL);
    SYSTEMTIME system_time;
    FILETIME file_time;
    unsigned long long time;
    GetSystemTime(&system_time);
    SystemTimeToFileTime(&system_time, &file_time);
    time = ((unsigned long long)file_time.dwLowDateTime);
    time += ((unsigned long long)file_time.dwHighDateTime) << 32;
    *sec = (int)((time - EPOCH) / 10000000L);
    *usec = (int)(system_time.wMilliseconds * 1000);
#else
    struct timeval tp;

#ifdef __linux__
    gettimeofday(&tp, NULL);
#else
    struct timezone tzp;
    gettimeofday(&tp, &tzp);
#endif

    *sec = tp.tv_sec;
    *usec = tp.tv_usec;
#endif
}
#else
void doom_gettime_impl(int* sec, int* usec)
{
    *sec = 0;
    *usec = 0;
}
#endif


#if defined(DOOM_IMPLEMENT_EXIT)
#include <stdlib.h>
void doom_exit_impl(int code)
{
    exit(code);
}
#else
void doom_exit_impl(int code) {}
#endif


#if defined(DOOM_IMPLEMENT_GETENV)
#include <stdlib.h>
char* doom_getenv_impl(const char* var)
{
    return getenv(var);
}
#else
char* doom_getenv_impl(const char* var) { return 0; }
#endif


void doom_memset(void* ptr, int value, int num)
{
    unsigned char* p = ptr;
    for (int i = 0; i < num; ++i, ++p)
    {
        *p = (unsigned char)value;
    }
}


void* doom_memcpy(void* destination, const void* source, int num)
{
    unsigned char* dst = destination;
    const unsigned char* src = source;

    for (int i = 0; i < num; ++i, ++dst, ++src)
    {
        *dst = *src;
    }

    return destination;
}


int doom_strlen(const char* str)
{
    int len = 0;
    while (*str++) ++len;
    return len;
}


char* doom_concat(char* dst, const char* src)
{
    char* ret = dst;
    dst += doom_strlen(dst);

    while (*src) *dst++ = *src++;
    *dst = *src; // \0

    return ret;
}


char* doom_strcpy(char* dst, const char* src)
{
    char* ret = dst;

    while (*src) *dst++ = *src++;
    *dst = *src; // \0

    return ret;
}


char* doom_strncpy(char* dst, const char* src, int num)
{
    int i = 0;

    for (; i < num; ++i)
    {
        if (!src[i]) break;
        dst[i] = src[i];
    }

    while (i < num) dst[i++] = '\0';

    return dst;
}


int doom_strcmp(const char* str1, const char* str2)
{
    int ret = 0;

    while (!(ret = *(unsigned char*)str1 - *(unsigned char*) str2) && *str1)
        ++str1, ++str2;

    if (ret < 0)
        ret = -1;
    else if (ret > 0)
        ret = 1;

    return (ret);
}


int doom_strncmp(const char* str1, const char* str2, int n)
{
    int ret = 0;
    int count = 1;

    while (!(ret = *(unsigned char*)str1 - *(unsigned char*) str2) && *str1 && count++ < n)
        ++str1, ++str2;

    if (ret < 0)
        ret = -1;
    else if (ret > 0)
        ret = 1;

    return (ret);
}


int doom_toupper(int c)
{
    if (c >= 'a' && c <= 'z') return c - 'a' + 'A';
    return c;
}


int doom_strcasecmp(const char* str1, const char* str2)
{
    int ret = 0;

    while (!(ret = doom_toupper(*(unsigned char*)str1) - doom_toupper(*(unsigned char*)str2)) && *str1)
        ++str1, ++str2;

    if (ret < 0)
        ret = -1;
    else if (ret > 0)
        ret = 1;

    return (ret);
}


int doom_strncasecmp(const char* str1, const char* str2, int n)
{
    int ret = 0;
    int count = 1;

    while (!(ret = doom_toupper(*(unsigned char*)str1) - doom_toupper(*(unsigned char*)str2)) && *str1 && count++ < n)
        ++str1, ++str2;

    if (ret < 0)
        ret = -1;
    else if (ret > 0)
        ret = 1;

    return (ret);
}


int doom_atoi(const char* str)
{
    int i = 0;
    int c;

    while ((c = *str++) != 0)
    {
        i *= 10;
        i += c - '0';
    }

    return i;
}


int doom_atox(const char* str)
{
    int i = 0;
    int c;

    while ((c = *str++) != 0)
    {
        i *= 16;
        if (c >= '0' && c <= '9')
            i += c - '0';
        else
            i += c - 'A' + 10;
    }

    return i;
}


const char* doom_itoa(int k, int radix)
{
    int i = k < 0 ? -k : k;
    if (i == 0)
    {
        itoa_buf[0] = '0';
        itoa_buf[1] = '\0';
        return itoa_buf;
    }

    int idx = k < 0 ? 1 : 0;
    int j = i;
    while (j)
    {
        j /= radix;
        idx++;
    }
    itoa_buf[idx] = '\0';

    if (radix == 10)
    {
        while (i)
        {
            itoa_buf[--idx] = '0' + (i % 10);
            i /= 10;
        }
    }
    else
    {
        while (i)
        {
            int k = (i & 0xF);
            if (k >= 10)
                itoa_buf[--idx] = 'A' + ((i & 0xF) - 10);
            else
                itoa_buf[--idx] = '0' + (i & 0xF);
            i >>= 4;
        }
    }

    if (k < 0) itoa_buf[0] = '-';

    return itoa_buf;
}


const char* doom_ctoa(char c)
{
    itoa_buf[0] = c;
    itoa_buf[1] = '\0';
    return itoa_buf;
}


const char* doom_ptoa(void* p)
{
    int idx = 0;
    unsigned long long i = (unsigned long long)p;

    itoa_buf[idx++] = '0';
    itoa_buf[idx++] = 'x';

    while (i)
    {
        int k = (i & 0xF);
        if (k >= 10)
            itoa_buf[idx++] = 'A' + ((i & 0xF) - 10);
        else
            itoa_buf[idx++] = '0' + (i & 0xF);
        i >>= 4;
    }

    itoa_buf[idx] = '\0';
    return itoa_buf;
}


int doom_fprint(void* handle, const char* str)
{
    return doom_write(handle, str, doom_strlen(str));
}


static default_t* get_default(const char* name)
{
    for (int i = 0; i < numdefaults; ++i)
    {
        if (doom_strcmp(defaults[i].name, name) == 0) return &defaults[i];
    }
    return 0;
}


void doom_set_resolution(int width, int height)
{
    if (width <= 0 || height <= 0) return;
    // SCREENWIDTH = width;
    // SCREENHEIGHT = height;
}


void doom_set_default_int(const char* name, int value)
{
    default_t* def = get_default(name);
    if (!def) return;
    def->defaultvalue = value;
}


void doom_set_default_string(const char* name, const char* value)
{
    default_t* def = get_default(name);
    if (!def) return;
    def->default_text_value = (char*)value;
}


void doom_set_print(doom_print_fn print_fn)
{
    doom_print = print_fn;
}


void doom_set_malloc(doom_malloc_fn malloc_fn, doom_free_fn free_fn)
{
    doom_malloc = malloc_fn;
    doom_free = free_fn;
}


void doom_set_file_io(doom_open_fn open_fn,
                      doom_close_fn close_fn,
                      doom_read_fn read_fn,
                      doom_write_fn write_fn,
                      doom_seek_fn seek_fn,
                      doom_tell_fn tell_fn,
                      doom_eof_fn eof_fn)
{
    doom_open = open_fn;
    doom_close = close_fn;
    doom_read = read_fn;
    doom_write = write_fn;
    doom_seek = seek_fn;
    doom_tell = tell_fn;
    doom_eof = eof_fn;
}


void doom_set_gettime(doom_gettime_fn gettime_fn)
{
    doom_gettime = gettime_fn;
}


void doom_set_exit(doom_exit_fn exit_fn)
{
    doom_exit = exit_fn;
}


void doom_set_getenv(doom_getenv_fn getenv_fn)
{
    doom_getenv = getenv_fn;
}


void doom_init(int argc, char** argv, int flags)
{
    if (!doom_print) doom_print = doom_print_impl;
    if (!doom_malloc) doom_malloc = doom_malloc_impl;
    if (!doom_free) doom_free = doom_free_impl;
    if (!doom_open) doom_open = doom_open_impl;
    if (!doom_close) doom_close = doom_close_impl;
    if (!doom_read) doom_read = doom_read_impl;
    if (!doom_write) doom_write = doom_write_impl;
    if (!doom_seek) doom_seek = doom_seek_impl;
    if (!doom_tell) doom_tell = doom_tell_impl;
    if (!doom_eof) doom_eof = doom_eof_impl;
    if (!doom_gettime) doom_gettime = doom_gettime_impl;
    if (!doom_exit) doom_exit = doom_exit_impl;
    if (!doom_getenv) doom_getenv = doom_getenv_impl;

    screen_buffer = doom_malloc(SCREENWIDTH * SCREENHEIGHT);
    for (int b = 0; b < FINAL_SCREEN_BUFFER_COUNT; ++b)
    {
        unsigned char* raw = doom_malloc(DOOM_FRAMEBUFFER_WIDTH * DOOM_FRAMEBUFFER_HEIGHT * 4 + DOOM_FRAMEBUFFER_ALIGN - 1);
        unsigned long long misalign = (unsigned long long)raw % DOOM_FRAMEBUFFER_ALIGN;
        final_screen_buffers[b] = raw + (misalign ? DOOM_FRAMEBUFFER_ALIGN - misalign : 0);
    }
    last_update_time = I_GetTime();

    myargc = argc;
    myargv = argv;
    doom_flags = flags;

    D_DoomMain();
}


void doom_update(void)
{
    int now = I_GetTime();
    int delta_time = now - last_update_time;

    while (delta_time-- > 0)
    {
        if (is_wiping_screen)
            D_UpdateWipe();
        else
            D_DoomLoop();
    }

    last_update_time = now;
}


void doom_force_update(void)
{
    if (is_wiping_screen)
        D_UpdateWipe();
    else
        D_DoomLoop();
}


const unsigned char* doom_get_framebuffer(int channels)
{
    int i;

    doom_memcpy(screen_buffer, screens[0], SCREENWIDTH * SCREENHEIGHT);

    // Draw crosshair
    int at[CROSSHAIR_PIXELS];
    int count = crosshair_pixels(at);
    for (i = 0; i < count; ++i)
        screen_buffer[at[i]] = 4;

    if (channels == 1 && DOOM_FRAMEBUFFER_WIDTH == SCREENWIDTH && DOOM_FRAMEBUFFER_HEIGHT == SCREENHEIGHT &&
        DOOM_LETTERBOX_LEFT == 0 && DOOM_LETTERBOX_TOP == 0 && DOOM_LETTERBOX_RIGHT == 0 && DOOM_LETTERBOX_BOTTOM == 0)
        return screen_buffer;
    if (channels != 1 && channels != 3 && channels != 4)
        return 0;

    unsigned char* final_screen_buffer = final_screen_buffers[final_screen_index];
    final_screen_index = (final_screen_index + 1) % FINAL_SCREEN_BUFFER_COUNT;

    int row_bytes = DOOM_FRAMEBUFFER_WIDTH * channels;
    int previous_source_y = -1;
    for (int y = 0; y < DOOM_FRAMEBUFFER_HEIGHT; ++y)
    {
        unsigned char* output = final_screen_buffer + y * row_bytes;
        int picture_row = y >= DOOM_LETTERBOX_TOP && y < DOOM_LETTERBOX_TOP + DOOM_PICTURE_HEIGHT;
        int source_y = (y - DOOM_LETTERBOX_TOP) * SCREENHEIGHT / DOOM_PICTURE_HEIGHT;
        if (picture_row && source_y == previous_source_y)
        {
            doom_memcpy(output, output - row_bytes, row_bytes);
            continue;
        }
        previous_source_y = picture_row ? source_y : -1;
        const unsigned char* source = screen_buffer + (picture_row ? source_y : 0) * SCREENWIDTH;
        for (int x = 0; x < DOOM_FRAMEBUFFER_WIDTH; ++x)
        {
            if (!picture_row || x < DOOM_LETTERBOX_LEFT || x >= DOOM_PICTURE_RIGHT)
            {
                // 레터박스: 검정 (1채널은 팔레트 0)
                *output++ = 0;
                if (channels != 1)
                {
                    *output++ = 0;
                    *output++ = 0;
                    if (channels == 4)
                        *output++ = 255;
                }
                continue;
            }
            unsigned char index = source[(x - DOOM_LETTERBOX_LEFT) / (DOOM_FRAMEBUFFER_WIDTH / SCREENWIDTH)];
            if (channels == 1)
            {
                *output++ = index;
            }
            else
            {
                const unsigned char* color = screen_palette + index * 3;
                *output++ = color[0];
                *output++ = color[1];
                *output++ = color[2];
                if (channels == 4)
                    *output++ = 255;
            }
        }
    }
#ifdef DOOM_USE_VGA_SIZE
    if (!is_wiping_screen)
        V_DrawTextBoxes(final_screen_buffer, channels, screen_palette, 0, 0);
#endif
    return final_screen_buffer;
}


void doom_set_screen(unsigned char* screen)
{
    doom_screen = screen;
}


void doom_set_render_funcs(const doom_render_funcs_t* funcs)
{
    extern doom_render_funcs_t doom_render_funcs;
    doom_render_funcs = *funcs;
}


const unsigned char* doom_get_colormaps(void)
{
    extern unsigned char* colormaps;
    return colormaps;
}


const unsigned char* doom_get_screen_palette(void)
{
    return screen_palette;
}


void doom_draw_crosshair(int draw)
{
    if (draw)
    {
        crosshair_drawn = crosshair_pixels(crosshair_at);
        for (int i = 0; i < crosshair_drawn; ++i)
        {
            crosshair_saved[i] = screens[0][crosshair_at[i]];
            screens[0][crosshair_at[i]] = 4;
        }
        return;
    }
    for (int i = 0; i < crosshair_drawn; ++i)
        screens[0][crosshair_at[i]] = crosshair_saved[i];
    crosshair_drawn = 0;
}


#ifdef DOOM_USE_VGA_SIZE
void doom_draw_text_boxes(unsigned char* rgb, unsigned char* mask, int mask_stride)
{
    if (!is_wiping_screen)
        V_DrawTextBoxes(rgb, 3, screen_palette, mask, mask_stride);
}
#endif


unsigned long doom_tick_midi(void)
{
    return I_TickSong();
}


short* doom_get_sound_buffer(void)
{
    I_UpdateSound();
    return mixbuffer;
}


void doom_key_down(doom_key_t key)
{
    event_t event;
    event.type = ev_keydown;
    event.data1 = (int)key;
    D_PostEvent(&event);
}


void doom_key_up(doom_key_t key)
{
    event_t event;
    event.type = ev_keyup;
    event.data1 = (int)key;
    D_PostEvent(&event);
}


void doom_button_down(doom_button_t button)
{
    button_states[button] = 1;

    event_t event;
    event.type = ev_mouse;
    event.data1 =
        (button_states[0]) |
        (button_states[1] ? 2 : 0) |
        (button_states[2] ? 4 : 0);
    event.data2 = event.data3 = 0;
    D_PostEvent(&event);
}


void doom_button_up(doom_button_t button)
{
    button_states[button] = 0;

    event_t event;
    event.type = ev_mouse;
    event.data1 =
        (button_states[0]) |
        (button_states[1] ? 2 : 0) |
        (button_states[2] ? 4 : 0);

    event.data1 =
        event.data1
        ^ (button_states[0] ? 1 : 0)
        ^ (button_states[1] ? 2 : 0)
        ^ (button_states[2] ? 4 : 0);

    event.data2 = event.data3 = 0;
    D_PostEvent(&event);
}


void doom_mouse_move(int delta_x, int delta_y)
{
    event_t event;

    event.type = ev_mouse;
    event.data1 =
        (button_states[0]) |
        (button_states[1] ? 2 : 0) |
        (button_states[2] ? 4 : 0);
    event.data2 = delta_x;
    event.data3 = -delta_y;

    if (event.data2 || event.data3)
    {
        D_PostEvent(&event);
    }
}
