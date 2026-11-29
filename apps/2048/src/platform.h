#ifndef GAME2048_PLATFORM_H
#define GAME2048_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FRAME_WIDTH = 640, FRAME_HEIGHT = 480, PIXEL_BYTES = 3 };
enum { BUTTON_A = 1u << 0, BUTTON_B = 1u << 1, BUTTON_P = 1u << 2 };

typedef struct {
    int x;
    int y;
    unsigned buttons;
    bool close_requested;
} controls_t;

void game_run(void);
uint64_t platform_clock_us(void);
controls_t platform_poll(void);
void platform_present(const uint8_t* pixels);
bool platform_read_record(const char* root_path, void* data, size_t size);
bool platform_write_record(const char* root_path, const void* data, size_t size);

#endif
