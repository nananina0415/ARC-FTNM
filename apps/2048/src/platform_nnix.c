#include "platform.h"

#include "device/hdmi.h"
#include "sys.h"

_Static_assert(FRAME_WIDTH == HDMI_WIDTH && FRAME_HEIGHT == HDMI_HEIGHT, "HDMI framebuffer size");
_Static_assert(FRAME_ALIGN % HDMI_FRAME_ALIGN == 0, "HDMI framebuffer alignment");

int main(void)
{
    game_run();
    return 0;
}

uint64_t platform_clock_us(void)
{
    int sec, usec;
    sys_gettime(&sec, &usec);
    return (uint64_t)(uint32_t)sec * 1000000 + (unsigned)usec;
}

controls_t platform_poll(void)
{
    joystick_t joystick;
    if (sys_input_joystick(0, &joystick) != 0) return (controls_t){0};

    controls_t controls = {.x = joystick.axis_x, .y = joystick.axis_y};
    if (joystick.buttons & JOY_BTN_A) controls.buttons |= BUTTON_A;
    if (joystick.buttons & JOY_BTN_B) controls.buttons |= BUTTON_B;
    if (joystick.buttons & JOY_BTN_P) controls.buttons |= BUTTON_P;
    return controls;
}

void platform_present(const uint8_t* pixels)
{
    sys_video_present(1, pixels);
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
