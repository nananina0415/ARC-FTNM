#ifndef CATJUMP_PLATFORM_H
#define CATJUMP_PLATFORM_H

#include <stddef.h>
#include <stdint.h>

#include "game.h"

// NNIX HDMI에 넘기는 프레임버퍼의 주소는 HDMI_FRAME_ALIGN 바이트에 맞춰야 한다.
#define FRAME_ALIGN 32

enum {
    FRAME_SCALE = 2, FRAME_WIDTH = FRAME_SCALE * VIEW_WIDTH, FRAME_HEIGHT = FRAME_SCALE * VIEW_HEIGHT, PIXEL_BYTES = 3,
    PCM_RATE = 11025, PCM_CHANNELS = 2, PCM_BLOCK_FRAMES = 512, MICROSECONDS_PER_SECOND = 1000000
};

enum {
    BUTTON_A = 1u << 0,
    BUTTON_B = 1u << 1,
    BUTTON_P = 1u << 2,
    STICK_UP = 1u << 3,
    STICK_DOWN = 1u << 4,
    WINDOW_CLOSE = 1u << 5, BUTTON_ENTER = 1u << 6
};

void game_run(void);
uint64_t platform_clock_us(void);
uint32_t platform_poll(void);
bool platform_frame_ready(void);
void platform_present(const uint8_t* pixels);
unsigned platform_audio_period_us(void);
void platform_play_audio(const int16_t* samples, size_t bytes);

#endif
