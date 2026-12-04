#include "platform.h"

#include "device/hdmi.h"
#include "sys.h"

_Static_assert(FRAME_WIDTH == HDMI_WIDTH && FRAME_HEIGHT == HDMI_HEIGHT, "HDMI framebuffer size");
_Static_assert(FRAME_ALIGN % HDMI_FRAME_ALIGN == 0, "HDMI framebuffer alignment");

static bool frame_failed;

int main(void)
{
    game_run();
    return frame_failed ? 1 : 0;
}

uint64_t platform_clock_us(void)
{
    int sec, usec;
    sys_gettime(&sec, &usec);
    return (uint64_t)(uint32_t)sec * 1000000 + (unsigned)usec;
}

controls_t platform_poll(void)
{
    if (frame_failed) return (controls_t){.close_requested = true};

    joystick_t joystick;
    if (sys_input_joystick(0, &joystick) != 0) return (controls_t){0};

    controls_t controls = {.x = joystick.axis_x, .y = joystick.axis_y};
    if (joystick.buttons & JOY_BTN_A) controls.buttons |= BUTTON_A;
    if (joystick.buttons & JOY_BTN_B) controls.buttons |= BUTTON_B;
    if (joystick.buttons & JOY_BTN_C) controls.buttons |= BUTTON_C;
    if (joystick.buttons & JOY_BTN_P) controls.buttons |= BUTTON_P;
    if (joystick.buttons & JOY_BTN_W) controls.buttons |= BUTTON_W;
    if (joystick.buttons & JOY_BTN_X) controls.buttons |= BUTTON_X;
    return controls;
}

void platform_name_entry(bool enabled)
{
    (void)enabled;
}

void platform_present(const uint8_t* pixels)
{
    while (hdmi_frame_pending()) {}
    frame_failed = sys_video_present(1, pixels) != 0;
    while (hdmi_frame_pending()) {}
}

bool platform_read_record(const char* root_path, void* data, size_t size)
{
    const long file = sys_fopen(0, root_path);
    if (file < 0) return false;
    const long bytes = sys_fread((int)file, data, size);
    sys_fclose((int)file);
    return bytes == (long)size;
}

bool platform_write_record(const char* root_path, const void* data, size_t size)
{
    const long file = sys_fopen(1, root_path);
    if (file < 0) return false;
    const long bytes = sys_fwrite((int)file, data, size);
    const long closed = sys_fclose((int)file);
    return bytes == (long)size && closed == 0;
}
