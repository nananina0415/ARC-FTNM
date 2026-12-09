#ifndef TETRIS_PLATFORM_H
#define TETRIS_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FRAME_WIDTH = 640, FRAME_HEIGHT = 480, PIXEL_BYTES = 3 };
#define FRAME_ALIGN 32
enum {
    BUTTON_A = 1u << 0, BUTTON_B = 1u << 1, BUTTON_C = 1u << 2, BUTTON_P = 1u << 3,
    BUTTON_W = 1u << 4, BUTTON_X = 1u << 5, BUTTON_D = 1u << 6, BUTTON_Y = 1u << 7,
    BUTTON_Z = 1u << 8, INPUT_TEXT_BYTES = 64
};

typedef struct {
    int x;
    int y;
    unsigned buttons;
    bool close_requested;
    char text[INPUT_TEXT_BYTES];
} controls_t;

void game_run(void);
uint64_t platform_clock_us(void);
controls_t platform_poll(void);
void platform_name_entry(bool enabled);
void platform_present(const uint8_t* pixels);
bool platform_midi_open(void);
void platform_midi_send(uint32_t message);
void platform_midi_close(void);
bool platform_read_record(const char* path, void* data, size_t size);
bool platform_write_record(const char* path, const void* data, size_t size);

#endif
