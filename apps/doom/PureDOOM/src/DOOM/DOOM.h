//-----------------------------------------------------------------------------
//
// Copyright (C) 1993-1996 by id Software, Inc.
//
// This source is available for distribution and/or modification
// only under the terms of the DOOM Source Code License as
// published by id Software. All rights reserved.
//
// The source is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// FITNESS FOR A PARTICULAR PURPOSE. See the DOOM Source Code License
// for more details.
//
//-----------------------------------------------------------------------------
/* Pure DOOM usage

   Do this:
      #define DOOM_IMPLEMENTATION
   before you include this file in *one* C or C++ file to create the implementation.

   // i.e. it should look like this:
   #include ...
   #include ...
   #include ...
   #define DOOM_IMPLEMENTATION
   #include "PureDOOM.h"

*/
//-----------------------------------------------------------------------------


#ifndef __DOOM_H__
#define __DOOM_H__


// Sample rate of sound samples from doom
#define DOOM_SAMPLERATE 11025

// MIDI tick needs to be called 140 times per seconds
#define DOOM_MIDI_RATE 140

#define DOOM_RENDER_WIDTH 320
#define DOOM_RENDER_HEIGHT 200
#ifdef DOOM_USE_VGA_SIZE
#define DOOM_FRAMEBUFFER_WIDTH 640
#define DOOM_FRAMEBUFFER_HEIGHT 480
#else
#define DOOM_FRAMEBUFFER_WIDTH DOOM_RENDER_WIDTH
#define DOOM_FRAMEBUFFER_HEIGHT DOOM_RENDER_HEIGHT
#endif

// 레터박스: 프레임버퍼 가장자리에서 게임 화면을 그리지 않고 검게 채우는 화소 수.
// 게임 화면은 왼쪽·위에서 시작해 오른쪽·아래에서 멈춘다. 세로는 남은 줄 수에 맞춰 늘리고, 가로 배율은 그대로 둔다.
#ifndef DOOM_LETTERBOX_LEFT
#define DOOM_LETTERBOX_LEFT 0
#endif
#ifndef DOOM_LETTERBOX_TOP
#define DOOM_LETTERBOX_TOP 0
#endif
#ifndef DOOM_LETTERBOX_RIGHT
#define DOOM_LETTERBOX_RIGHT 0
#endif
#ifndef DOOM_LETTERBOX_BOTTOM
#define DOOM_LETTERBOX_BOTTOM 0
#endif
#define DOOM_PICTURE_HEIGHT (DOOM_FRAMEBUFFER_HEIGHT - DOOM_LETTERBOX_TOP - DOOM_LETTERBOX_BOTTOM)
#define DOOM_PICTURE_RIGHT (DOOM_FRAMEBUFFER_WIDTH - DOOM_LETTERBOX_RIGHT)

// Hide menu options. If for say your platform doesn't support mouse or
// MIDI playback, you can hide these settings from the menu.
#define DOOM_FLAG_HIDE_MOUSE_OPTIONS 1 // Remove mouse options from menu
#define DOOM_FLAG_HIDE_SOUND_OPTIONS 2 // Remove sound options from menu
#define DOOM_FLAG_HIDE_MUSIC_OPTIONS 4 // Remove music options from menu

// Darken background when menu is open, making it more readable. This
// uses a bit more CPU and redraws the HUD every frame
#define DOOM_FLAG_MENU_DARKEN_BG 8


#ifdef DOOM_USE_VGA_SIZE
#ifdef __cplusplus
typedef char16_t doom_char_t;
#else
#include <stdint.h>
typedef uint_least16_t doom_char_t;
#endif
typedef char doom_text_unit_must_be_two_bytes[sizeof(doom_char_t) == 2 ? 1 : -1];
#define DOOM_TEXT(literal) u##literal
#else
typedef char doom_char_t;
#define DOOM_TEXT(literal) literal
#endif

#if __cplusplus
extern "C" {
#endif

typedef enum
{
    DOOM_SEEK_CUR = 1,
    DOOM_SEEK_END = 2,
    DOOM_SEEK_SET = 0
} doom_seek_t;


typedef void(*doom_print_fn)(const char* str);
typedef void*(*doom_malloc_fn)(int size);
typedef void(*doom_free_fn)(void* ptr);
typedef void*(*doom_open_fn)(const char* filename, const char* mode);
typedef void(*doom_close_fn)(void* handle);
typedef int(*doom_read_fn)(void* handle, void *buf, int count);
typedef int(*doom_write_fn)(void* handle, const void *buf, int count);
typedef int(*doom_seek_fn)(void* handle, int offset, doom_seek_t origin);
typedef int(*doom_tell_fn)(void* handle);
typedef int(*doom_eof_fn)(void* handle);
typedef void(*doom_gettime_fn)(int* sec, int* usec);
typedef void(*doom_exit_fn)(int code);
typedef char*(*doom_getenv_fn)(const char* var);


// Doom key mapping
typedef enum
{
    DOOM_KEY_UNKNOWN = -1,
    DOOM_KEY_TAB = 9,
    DOOM_KEY_ENTER = 13,
    DOOM_KEY_ESCAPE = 27,
    DOOM_KEY_SPACE = 32,
    DOOM_KEY_APOSTROPHE = '\'',
    DOOM_KEY_MULTIPLY = '*',
    DOOM_KEY_COMMA = ',',
    DOOM_KEY_MINUS = 0x2d,
    DOOM_KEY_PERIOD = '.',
    DOOM_KEY_SLASH = '/',
    DOOM_KEY_0 = '0',
    DOOM_KEY_1 = '1',
    DOOM_KEY_2 = '2',
    DOOM_KEY_3 = '3',
    DOOM_KEY_4 = '4',
    DOOM_KEY_5 = '5',
    DOOM_KEY_6 = '6',
    DOOM_KEY_7 = '7',
    DOOM_KEY_8 = '8',
    DOOM_KEY_9 = '9',
    DOOM_KEY_SEMICOLON = ';',
    DOOM_KEY_EQUALS = 0x3d,
    DOOM_KEY_LEFT_BRACKET = '[',
    DOOM_KEY_RIGHT_BRACKET = ']',
    DOOM_KEY_A = 'a',
    DOOM_KEY_B = 'b',
    DOOM_KEY_C = 'c',
    DOOM_KEY_D = 'd',
    DOOM_KEY_E = 'e',
    DOOM_KEY_F = 'f',
    DOOM_KEY_G = 'g',
    DOOM_KEY_H = 'h',
    DOOM_KEY_I = 'i',
    DOOM_KEY_J = 'j',
    DOOM_KEY_K = 'k',
    DOOM_KEY_L = 'l',
    DOOM_KEY_M = 'm',
    DOOM_KEY_N = 'n',
    DOOM_KEY_O = 'o',
    DOOM_KEY_P = 'p',
    DOOM_KEY_Q = 'q',
    DOOM_KEY_R = 'r',
    DOOM_KEY_S = 's',
    DOOM_KEY_T = 't',
    DOOM_KEY_U = 'u',
    DOOM_KEY_V = 'v',
    DOOM_KEY_W = 'w',
    DOOM_KEY_X = 'x',
    DOOM_KEY_Y = 'y',
    DOOM_KEY_Z = 'z',
    DOOM_KEY_BACKSPACE = 127,
    DOOM_KEY_CTRL = (0x80 + 0x1d), // Both left and right
    DOOM_KEY_LEFT_ARROW = 0xac,
    DOOM_KEY_UP_ARROW = 0xad,
    DOOM_KEY_RIGHT_ARROW = 0xae,
    DOOM_KEY_DOWN_ARROW = 0xaf,
    DOOM_KEY_SHIFT = (0x80 + 0x36), // Both left and right
    DOOM_KEY_ALT = (0x80 + 0x38), // Both left and right
    DOOM_KEY_F1 = (0x80 + 0x3b),
    DOOM_KEY_F2 = (0x80 + 0x3c),
    DOOM_KEY_F3 = (0x80 + 0x3d),
    DOOM_KEY_F4 = (0x80 + 0x3e),
    DOOM_KEY_F5 = (0x80 + 0x3f),
    DOOM_KEY_F6 = (0x80 + 0x40),
    DOOM_KEY_F7 = (0x80 + 0x41),
    DOOM_KEY_F8 = (0x80 + 0x42),
    DOOM_KEY_F9 = (0x80 + 0x43),
    DOOM_KEY_F10 = (0x80 + 0x44),
    DOOM_KEY_F11 = (0x80 + 0x57),
    DOOM_KEY_F12 = (0x80 + 0x58),
    DOOM_KEY_PAUSE = 0xff
} doom_key_t;


// Mouse button mapping
typedef enum
{
    DOOM_LEFT_BUTTON = 0,
    DOOM_RIGHT_BUTTON = 1,
    DOOM_MIDDLE_BUTTON = 2
} doom_button_t;


// For the software renderer. Default is 320x200
void doom_set_resolution(int width, int height);

// Set default configurations. Lets say, changing arrows to WASD as default controls
void doom_set_default_int(const char* name, int value);
void doom_set_default_string(const char* name, const char* value);

// set callbacks
void doom_set_print(doom_print_fn print_fn);
void doom_set_malloc(doom_malloc_fn malloc_fn, doom_free_fn free_fn);
void doom_set_file_io(doom_open_fn open_fn,
                      doom_close_fn close_fn,
                      doom_read_fn read_fn,
                      doom_write_fn write_fn,
                      doom_seek_fn seek_fn,
                      doom_tell_fn tell_fn,
                      doom_eof_fn eof_fn);
void doom_set_gettime(doom_gettime_fn gettime_fn);
void doom_set_exit(doom_exit_fn exit_fn);
void doom_set_getenv(doom_getenv_fn getenv_fn);

// Initializes DOOM and start things up. Call only call one
void doom_init(int argc, char** argv, int flags);

// Call this every frame
void doom_update(void); // This will update at 35 FPS
void doom_force_update(void); // This will run a frame everytime it's called, regardless of FPS.

#ifdef DOOM_USE_VGA_SIZE
#define DOOM_TEXT_CELL_WIDTH 8
#define DOOM_TEXT_CELL_HEIGHT 16

typedef struct
{
    const doom_char_t* text;
    int xoffset;
    int yoffset;
    int boxwidth;
    int boxheight;
} doom_textbox_t;

// 프레임에 사용할 UTF-16 문자열을 복사한다. 위치는 픽셀, 크기는 글자 칸 단위다.
void doom_push_textbox(const doom_textbox_t* box);
#endif

// Channels: 1 = indexed, 3 = RGB, 4 = RGBA
const unsigned char* doom_get_framebuffer(int channels);

// 화면(SCREENWIDTH × SCREENHEIGHT 팔레트 번호)을 앱이 준 메모리에 둔다. doom_init 전에 부른다.
// 앱이 화면과 팔레트를 직접 내보낼 때 쓰며, 그때는 doom_get_framebuffer 대신 아래 함수로 덧그림을 그린다.
void doom_set_screen(unsigned char* screen);
// 지금 팔레트(256 × RGB)
const unsigned char* doom_get_screen_palette(void);
// 조준점: draw=1이면 화면에 그리고 덮은 화소를 보관한다. 0이면 보관한 화소로 되돌린다
void doom_draw_crosshair(int draw);

// 그리기 가속: 기본 화질의 기둥(R_DrawColumn), 가로 span(R_DrawSpan), 화면 어둡게 하기(V_DarkenScreen)를 앱 함수로 그린다.
// doom_init 전에 부른다. 함수가 0이 아닌 값을 돌려주거나 함수 포인터가 0이면 원래 함수로 그린다.
// dest는 화면 처음부터의 바이트 위치, colormap은 doom_get_colormaps() 안의 256바이트 표 하나다.
//   column: 화소 i(0 ≤ i < count)에 screen[dest + i × SCREENWIDTH] = colormap[source[((frac + i × step) >> 16) & 127]]
//   span: 화소 i에 screen[dest + i] = colormap[flat[((yfrac >> 10) & 0xFC0) | ((xfrac >> 16) & 63)]], 그 뒤 xfrac += xstep, yfrac += ystep
//   darken: 줄 top부터 화면 끝까지 screen[i] = colormap[screen[i]]
//   wait: 앞서 넘긴 그리기가 끝날 때까지 기다린다. 겹쳐 그리는 스프라이트 앞, CPU가 화면을 읽거나 쓰기 전에 부른다
typedef struct
{
    int (*column)(const unsigned char* source, int dest, int count, const unsigned char* colormap,
                  unsigned int frac, unsigned int step);
    int (*span)(const unsigned char* flat, int dest, int count, const unsigned char* colormap,
                unsigned int xfrac, unsigned int yfrac, unsigned int xstep, unsigned int ystep);
    int (*darken)(int top, const unsigned char* colormap);
    void (*wait)(void);
} doom_render_funcs_t;
void doom_set_render_funcs(const doom_render_funcs_t* funcs);
// colormap 표(34 × 256바이트). 렌더러가 쓰는 colormap은 모두 이 안에 있다. doom_init 뒤에 쓴다
const unsigned char* doom_get_colormaps(void);
#ifdef DOOM_USE_VGA_SIZE
// 글자 상자를 RGB 프레임(DOOM_FRAMEBUFFER_WIDTH × DOOM_FRAMEBUFFER_HEIGHT × 3)에 그린다.
// mask가 0이 아니면 그린 화소의 비트를 켠다: 줄 y가 y × mask_stride부터, 바이트 b의 비트 i가 화소 8b+i
void doom_draw_text_boxes(unsigned char* rgb, unsigned char* mask, int mask_stride);
#endif

// It is always 2048 bytes in size
short* doom_get_sound_buffer(void);

// Call this 140 times per second. Or about every 7ms. 
// Returns midi message. Keep calling it until it returns 0.
unsigned long doom_tick_midi(void);

// Events
void doom_key_down(doom_key_t key);
void doom_key_up(doom_key_t key);
void doom_button_down(doom_button_t button);
void doom_button_up(doom_button_t button);
void doom_mouse_move(int delta_x, int delta_y);


#ifdef __cplusplus
} // extern "C"
#endif

#endif
