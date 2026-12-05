#include "sys.h"
#include "engine.h"
#include "backend.h"

static haikyu_milliseconds audio_deadline;

bool haikyu_port_init(void)
{
    return true;
}

void haikyu_port_shutdown(void)
{
}

haikyu_milliseconds haikyu_performance_now(void)
{
    int seconds, microseconds;
    sys_gettime(&seconds, &microseconds);
    return (uint64_t)(uint32_t)seconds * HAIKYU_MILLISECONDS_PER_SECOND * HAIKYU_NUMBER_ONE +
           (uint64_t)(unsigned)microseconds * HAIKYU_NUMBER_ONE / HAIKYU_MILLISECONDS_PER_SECOND;
}

unsigned haikyu_backend_panel_state(void)
{
    static const uint32_t buttons[HAIKYU_PANEL_KEY_COUNT] = {
        [HAIKYU_PANEL_A] = JOY_BTN_A, [HAIKYU_PANEL_B] = JOY_BTN_B,
        [HAIKYU_PANEL_C] = JOY_BTN_C, [HAIKYU_PANEL_D] = JOY_BTN_D,
        [HAIKYU_PANEL_W] = JOY_BTN_W, [HAIKYU_PANEL_X] = JOY_BTN_X,
        [HAIKYU_PANEL_Y] = JOY_BTN_Y, [HAIKYU_PANEL_Z] = JOY_BTN_Z,
        [HAIKYU_PANEL_M] = JOY_BTN_M, [HAIKYU_PANEL_P] = JOY_BTN_P,
    };
    joystick_t stick;
    if (sys_input_joystick(0, &stick) != 0)
        return 0;

    enum { STICK_THRESHOLD = 40 };
    unsigned state = 0;
    if (stick.axis_x < -STICK_THRESHOLD) state |= HAIKYU_PANEL_BIT(HAIKYU_PANEL_LEFT);
    if (stick.axis_x > STICK_THRESHOLD) state |= HAIKYU_PANEL_BIT(HAIKYU_PANEL_RIGHT);
    if (stick.axis_y < -STICK_THRESHOLD) state |= HAIKYU_PANEL_BIT(HAIKYU_PANEL_UP);
    if (stick.axis_y > STICK_THRESHOLD) state |= HAIKYU_PANEL_BIT(HAIKYU_PANEL_DOWN);
    for (unsigned key = HAIKYU_PANEL_A; key < HAIKYU_PANEL_KEY_COUNT; ++key)
        if (stick.buttons & buttons[key])
            state |= HAIKYU_PANEL_BIT(key);
    return state;
}

void haikyu_backend_idle(void)
{
}

bool haikyu_backend_present(const void *pixels)
{
    while (hdmi_frame_pending())
        haikyu_port_audio_update(haikyu_performance_now());
    if (sys_video_present(1, pixels) != 0)
        return false;
    while (hdmi_frame_pending())
        haikyu_port_audio_update(haikyu_performance_now());
    return true;
}

void haikyu_backend_audio_idle(void)
{
    audio_deadline = 0;
}

bool haikyu_backend_audio_ready(haikyu_milliseconds now)
{
    if (now < audio_deadline)
        return false;
    /* HDMI 25.2 MHz에서 572 픽셀마다 오디오 틱이 오며, PCM 한 프레임은 네 틱을 쓴다. */
    enum { PIXEL_CLOCK_HZ = 25200000, PIXELS_PER_TICK = 572, TICKS_PER_FRAME = 4 };
    const haikyu_milliseconds period =
        (uint64_t)AUDIO_BUF_SAMPLES * PIXELS_PER_TICK * TICKS_PER_FRAME *
        HAIKYU_MILLISECONDS_PER_SECOND * HAIKYU_NUMBER_ONE / PIXEL_CLOCK_HZ;
    audio_deadline = !audio_deadline || now - audio_deadline >= period ? now + period / 4 : audio_deadline + period;
    return true;
}

void haikyu_backend_audio_write(const int16_t *samples, size_t bytes)
{
    sys_audio_write(samples, bytes);
}
