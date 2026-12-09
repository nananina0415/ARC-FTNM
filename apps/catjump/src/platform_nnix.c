#include "platform.h"

#include "device/audio.h"
#include "device/hdmi.h"
#include "sys.h"

_Static_assert(FRAME_WIDTH == HDMI_WIDTH && FRAME_HEIGHT == HDMI_HEIGHT, "HDMI frame size");
_Static_assert(FRAME_ALIGN % HDMI_FRAME_ALIGN == 0, "HDMI frame alignment");
_Static_assert(PCM_RATE == AUDIO_SAMPLE_RATE && PCM_CHANNELS == AUDIO_CHANNELS, "PCM format");

int main(void)
{
    game_run();
    return 0;
}

uint64_t platform_clock_us(void)
{
    int sec, usec;
    sys_gettime(&sec, &usec);
    return (uint64_t)(uint32_t)sec * MICROSECONDS_PER_SECOND + (unsigned)usec;
}

uint32_t platform_poll(void)
{
    enum { STICK_THRESHOLD = 40 };
    joystick_t stick;
    if (sys_input_joystick(0, &stick) != 0) return 0;
    uint32_t controls = 0;
    if (stick.buttons & JOY_BTN_A) controls |= BUTTON_A;
    if (stick.buttons & JOY_BTN_B) controls |= BUTTON_B;
    if (stick.buttons & JOY_BTN_P) controls |= BUTTON_P;
    if (stick.axis_y < -STICK_THRESHOLD) controls |= STICK_UP;
    if (stick.axis_y > STICK_THRESHOLD) controls |= STICK_DOWN;
    return controls;
}

bool platform_frame_ready(void)
{
    return !hdmi_frame_pending();
}

void platform_present(const uint8_t* pixels)
{
    sys_video_present(1, pixels);
}

unsigned platform_audio_period_us(void)
{
    // HDMI 오디오 틱은 화소 클록 572회마다 발생하며, PCM 한 프레임은 네 틱 동안 출력한다.
    enum { PIXEL_CLOCK_HZ = 25200000, PIXELS_PER_AUDIO_TICK = 572, TICKS_PER_PCM_FRAME = 4 };
    return (uint64_t)PCM_BLOCK_FRAMES * PIXELS_PER_AUDIO_TICK * TICKS_PER_PCM_FRAME *
           MICROSECONDS_PER_SECOND / PIXEL_CLOCK_HZ;
}

void platform_play_audio(const int16_t* samples, size_t bytes)
{
    sys_audio_write(samples, bytes);
}

bool platform_read_record(const char* path, void* data, size_t size)
{
    const long file = sys_fopen(0, path);
    if (file < 0) return false;
    const long bytes = sys_fread((int)file, data, size);
    sys_fclose((int)file);
    return bytes == (long)size;
}

bool platform_write_record(const char* path, const void* data, size_t size)
{
    const long file = sys_fopen(1, path);
    if (file < 0) return false;
    const long bytes = sys_fwrite((int)file, data, size);
    const long closed = sys_fclose((int)file);
    return bytes == (long)size && closed == 0;
}
