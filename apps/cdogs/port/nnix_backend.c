#include "nnix_backend.h"

#include <string.h>

#include "device/hdmi.h"
#include "sys.h"

#define PCM_DMA_ALIGNMENT 32
enum { RGB_CHANNELS = 3 };
enum { MICROSECONDS_PER_SECOND = 1000000 };
static uint64_t next_block_us;

uint64_t cdogs_nnix_time_us(void)
{
    int seconds, microseconds;
    sys_gettime(&seconds, &microseconds);
    return (uint64_t)(uint32_t)seconds * MICROSECONDS_PER_SECOND + (unsigned)microseconds;
}

bool cdogs_nnix_pcm_ready(void)
{
    return cdogs_nnix_time_us() >= next_block_us;
}

enum cdogs_nnix_result cdogs_nnix_present(const uint32_t *pixels, unsigned width, unsigned height,
                                         size_t pitch_pixels)
{
    static uint8_t frames[2][HDMI_HEIGHT][HDMI_WIDTH][RGB_CHANNELS]
        __attribute__((section(".bss.cdogs_video"), aligned(HDMI_FRAME_ALIGN)));
    static unsigned slot;

    if (!pixels || !width || !height || pitch_pixels < width ||
        pitch_pixels > SIZE_MAX / sizeof(*pixels) / height)
        return CDOGS_NNIX_ERROR;
    if (hdmi_frame_pending())
        return CDOGS_NNIX_BUSY;

    int logical_width = HDMI_WIDTH;
    int logical_height = HDMI_HEIGHT;
    if ((uint64_t)width * HDMI_HEIGHT > (uint64_t)height * HDMI_WIDTH)
        logical_height = (uint64_t)height * HDMI_WIDTH / width;
    else
        logical_width = (uint64_t)width * HDMI_HEIGHT / height;
    if (!logical_width) logical_width = 1;
    if (!logical_height) logical_height = 1;

    int left, right, top, bottom;
    letterbox_cols((HDMI_WIDTH - logical_width) / 2, logical_width, LETTERBOX_MERGE, &left, &right);
    letterbox_rows((HDMI_HEIGHT - logical_height) / 2, logical_height, LETTERBOX_MERGE, &top, &bottom);
    unsigned draw_width = right - left;
    unsigned draw_height = bottom - top;
    unsigned source_columns[HDMI_WIDTH];
    for (unsigned x = 0; x < draw_width; ++x)
        source_columns[x] = (uint64_t)x * width / draw_width;

    memset(frames[slot], 0, sizeof(frames[slot]));
    for (unsigned y = 0; y < draw_height; ++y) {
        size_t source_y = (uint64_t)y * height / draw_height;
        const uint32_t *source = pixels + source_y * pitch_pixels;
        uint8_t (*target)[RGB_CHANNELS] = frames[slot][top + y] + left;
        for (unsigned x = 0; x < draw_width; ++x) {
            uint32_t pixel = source[source_columns[x]];
            target[x][0] = (uint8_t)(pixel >> 16);
            target[x][1] = (uint8_t)(pixel >> 8);
            target[x][2] = (uint8_t)pixel;
        }
    }

    enum { HDMI_DEVICE = 1 };
    if (sys_video_present(HDMI_DEVICE, frames[slot]) != 0)
        return CDOGS_NNIX_ERROR;
    slot ^= 1;
    return CDOGS_NNIX_OK;
}

bool cdogs_nnix_poll_input(struct cdogs_nnix_input *input)
{
    joystick_t joystick = {0};
    bool connected = sys_input_joystick(0, &joystick) == 0;
    uint32_t previous = input->held;
    uint32_t held = connected ? joystick.buttons & ~JOY_BTN_P : 0;
    uint32_t pulse = connected ? joystick.buttons & JOY_BTN_P : 0;
    enum { AXIS_SCALE = 256 };
    *input = (struct cdogs_nnix_input){
        .axis_x = connected ? joystick.axis_x * AXIS_SCALE : 0,
        .axis_y = connected ? joystick.axis_y * AXIS_SCALE : 0,
        .held = held,
        .pressed = (held & ~previous) | pulse,
        .released = previous & ~held,
    };
    return connected;
}

enum cdogs_nnix_result cdogs_nnix_submit_pcm(const int16_t *samples, size_t frames)
{
    static int16_t blocks[2][AUDIO_BUF_SAMPLES * AUDIO_CHANNELS]
        __attribute__((aligned(PCM_DMA_ALIGNMENT)));
    static unsigned slot;

    if (!samples || !frames || frames > AUDIO_BUF_SAMPLES)
        return CDOGS_NNIX_ERROR;

    uint64_t now = cdogs_nnix_time_us();
    if (now < next_block_us)
        return CDOGS_NNIX_BUSY;

    size_t sample_count = frames * AUDIO_CHANNELS;
    memcpy(blocks[slot], samples, sample_count * sizeof(*samples));
    if (frames < AUDIO_BUF_SAMPLES)
        memset(blocks[slot] + sample_count, 0, sizeof(blocks[slot]) - sample_count * sizeof(*samples));
    if (sys_audio_write(blocks[slot], AUDIO_BUF_BYTES) != 0)
        return CDOGS_NNIX_ERROR;
    slot ^= 1;

    /* 물리 오디오 틱은 HDMI 25.2MHz에서 572 픽셀마다 발생한다. 믹서의 위상 기준은 44100이다. */
    enum { PIXEL_CLOCK_HZ = 25200000, PIXELS_PER_TICK = 572, MIXER_PHASE_RATE = 44100 };
    const uint64_t block_us =
        (uint64_t)AUDIO_BUF_SAMPLES * MIXER_PHASE_RATE * PIXELS_PER_TICK * MICROSECONDS_PER_SECOND /
        ((uint64_t)PIXEL_CLOCK_HZ * AUDIO_SAMPLE_RATE);
    /* 재생을 시작할 때 두 번째 블록을 미리 제출할 수 있게 여유를 준다. */
    if (!next_block_us || now - next_block_us >= block_us)
        next_block_us = now + block_us / 4;
    else
        next_block_us += block_us;
    return CDOGS_NNIX_OK;
}
