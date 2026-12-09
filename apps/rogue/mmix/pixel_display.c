#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "device/hdmi.h"
#include "sys.h"
#include "joystick.h"
#include "game/ui/glyph_bitmap.h"
#include "platform/pixel_display.h"

enum { POLL_INTERVAL_MS = 4 };

static uint8_t hdmi_buffers[2][HDMI_HEIGHT][HDMI_WIDTH][3] __attribute__((aligned(HDMI_FRAME_ALIGN)));
static unsigned int draw_buffer;
static int frame_width, frame_height;
static bool movement_input, inventory_input, direction_input;
static unsigned int previous_buttons;
static int previous_direction;
static uint64_t repeat_at;
static struct rogue_button_repeat button_repeat;
static uint64_t next_poll;

void pixel_begin(int width, int height)
{
    frame_width = width;
    frame_height = height;
}

void pixel_clear(void)
{
    memset(hdmi_buffers[draw_buffer], 0, sizeof hdmi_buffers[draw_buffer]);
}

static void put_glyph(int x, int y, uint16_t glyph, int width, int scale, int invert,
                      const dungeon_visual *visual, uint32_t color)
{
    if (x < 0 || y < 0 || x + width * scale > frame_width || y + GLYPH_SIZE * scale > frame_height)
        return;
    uint32_t pixels[GLYPH_SIZE][GLYPH_SIZE];
    if (visual)
        raster_tile(&pixels[0][0], GLYPH_SIZE, visual, invert, color);
    else
        raster_colored_glyph(&pixels[0][0], GLYPH_SIZE, glyph, width, invert, color);
    // 논리 640×480 좌표로 가운데 두고 레터박스 안 영역으로 옮긴다(device/letterbox.h).
    // 가로는 왼쪽 레터박스만큼 밀고 오른쪽 레터박스에서 멈춘다. 세로는 letterbox_y로 줄이며,
    // 같은 화면 줄에 모이는 논리 줄은 겹쳐 그린다(nnix 메뉴와 같은 방식)
    int left = (HDMI_WIDTH - frame_width) / 2;
    int top = (HDMI_HEIGHT - frame_height) / 2;
    for (int row = 0; row < GLYPH_SIZE; ++row) {
        for (int col = 0; col < width; ++col) {
            uint32_t rgb_color = pixels[row][col];
            for (int dy = 0; dy < scale; ++dy) {
                int logical_y = top + y + row * scale + dy;
                if (logical_y < 0 || logical_y >= HDMI_HEIGHT)
                    continue;
                int screen_y = letterbox_y(logical_y);
                for (int dx = 0; dx < scale; ++dx) {
                    int screen_x = HDMI_LETTERBOX_LEFT + left + x + col * scale + dx;
                    if (screen_x < HDMI_LETTERBOX_LEFT || screen_x >= HDMI_WIDTH - HDMI_LETTERBOX_RIGHT)
                        continue;
                    uint8_t *rgb = hdmi_buffers[draw_buffer][screen_y][screen_x];
                    rgb[0] = (uint8_t)(rgb_color >> 16);
                    rgb[1] = (uint8_t)(rgb_color >> 8);
                    rgb[2] = (uint8_t)rgb_color;
                }
            }
        }
    }
}

void pixel_glyph(int x, int y, uint16_t glyph, int width, int invert)
{
    pixel_colored_glyph(x, y, glyph, width, invert, 0);
}

void pixel_colored_glyph(int x, int y, uint16_t glyph, int width, int invert, uint32_t color)
{
    put_glyph(x, y, glyph, width, 1, invert, NULL, color);
}

void pixel_tile(int x, int y, const dungeon_visual *visual, int invert, uint32_t color)
{
    put_glyph(x, y, 0, GLYPH_SIZE, 1, invert, visual, color);
}

void pixel_scaled_glyph(int x, int y, uint16_t glyph, int width, int scale)
{
    put_glyph(x, y, glyph, width, scale, 0, NULL, 0);
}

void pixel_present(void)
{
    while (hdmi_frame_pending())
        ;
    if (sys_video_present(1, hdmi_buffers[draw_buffer]) != 0)
        return;
    while (hdmi_frame_pending())
        ;
    unsigned int next = draw_buffer ^ 1u;
    memcpy(hdmi_buffers[next], hdmi_buffers[draw_buffer], sizeof hdmi_buffers[next]);
    draw_buffer = next;
}

uint64_t pixel_ticks(void)
{
    int seconds = 0, microseconds = 0;
    sys_gettime(&seconds, &microseconds);
    return (uint64_t)(uint32_t)seconds * 1000 + (unsigned)microseconds / 1000;
}

static unsigned int controller_buttons(const joystick_t *joystick)
{
    unsigned int buttons = 0;
    if (joystick->buttons & JOY_BTN_A) buttons |= ROGUE_A;
    if (joystick->buttons & JOY_BTN_B) buttons |= ROGUE_B;
    if (joystick->buttons & JOY_BTN_C) buttons |= ROGUE_C;
    if (joystick->buttons & JOY_BTN_D) buttons |= ROGUE_D;
    if (joystick->buttons & JOY_BTN_W) buttons |= ROGUE_W;
    if (joystick->buttons & JOY_BTN_X) buttons |= ROGUE_X;
    if (joystick->buttons & JOY_BTN_Y) buttons |= ROGUE_Y;
    return buttons;
}

static int read_controller(int timeout_ms, enum rogue_input_context context)
{
    uint64_t deadline = timeout_ms < 0 ? UINT64_MAX : pixel_ticks() + (unsigned int)timeout_ms;
    for (;;) {
        uint64_t now = pixel_ticks();
        if (now >= deadline)
            return PIXEL_TIMEOUT;
        if (now < next_poll)
            continue;
        next_poll = now + POLL_INTERVAL_MS;
        joystick_t joystick = {0};
        sys_input_joystick(0, &joystick);
        unsigned int buttons = controller_buttons(&joystick);
        unsigned int pressed = buttons & ~previous_buttons;
        previous_buttons = buttons;
        int x = (joystick.axis_x > 0) - (joystick.axis_x < 0);
        int y = (joystick.axis_y > 0) - (joystick.axis_y < 0);
        int direction = rogue_joystick_direction(context, x, y, buttons);
        int action = rogue_joystick_buttons(context, buttons, pressed, now, &button_repeat);
        if (direction != previous_direction) {
            previous_direction = direction;
            repeat_at = now + ROGUE_FIRST_REPEAT_MS;
            if (!action)
                action = direction;
        } else if (rogue_joystick_direction_repeats(direction) && now >= repeat_at && !action) {
            repeat_at = now + ROGUE_REPEAT_MS;
            action = direction;
        }
        if (action)
            return action;
    }
}

int pixel_read_key(int timeout_ms)
{
    enum rogue_input_context context = movement_input ? ROGUE_DUNGEON :
                                      direction_input ? ROGUE_DIRECTION :
                                      inventory_input ? ROGUE_INVENTORY : ROGUE_MENU;
    return read_controller(timeout_ms, context);
}

int pixel_read_ui(int *column, int *row)
{
    *column = *row = -1;
    int key = read_controller(-1, ROGUE_TEXT_UI);
    switch (key) {
    case 'h': return UI_LEFT;
    case 'j': return UI_DOWN;
    case 'k': return UI_UP;
    case 'l': return UI_RIGHT;
    default: return key;
    }
}

void pixel_movement_input(int enabled) { movement_input = enabled != 0; }
void pixel_panel_inventory(int enabled) { inventory_input = enabled != 0; }
void pixel_direction_input(int enabled) { direction_input = enabled != 0; }
void pixel_text_input(int enabled) { (void)enabled; }
int pixel_toggle_debug_grid(void) { return 0; }
void pixel_hide(void) {}
void pixel_show(void) {}
void pixel_flush_keys(void) { repeat_at = pixel_ticks() + ROGUE_FIRST_REPEAT_MS; }
