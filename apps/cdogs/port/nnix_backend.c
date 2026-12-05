#include "nnix_backend.h"

#include <string.h>

#include "device/hdmi.h"
#include "sys.h"

#define PCM_DMA_ALIGNMENT 32
enum { RGB_CHANNELS = 3 };
enum { MICROSECONDS_PER_SECOND = 1000000 };
static uint64_t next_block_us;

enum { VIDEO_BUFFER_COUNT = 3 };
static uint8_t frames[VIDEO_BUFFER_COUNT][HDMI_HEIGHT][HDMI_WIDTH][RGB_CHANNELS]
    __attribute__((section(".bss.cdogs_video"), aligned(HDMI_FRAME_ALIGN)));
static unsigned video_slot;
static bool video_queued;
typedef struct {
    unsigned width, height;
    unsigned draw_width, draw_height;
    int left, top;
    unsigned source_columns[HDMI_WIDTH];
    unsigned source_rows[HDMI_HEIGHT];
    bool clear[VIDEO_BUFFER_COUNT];
} VideoScale;
static VideoScale video_scale;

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

enum cdogs_nnix_result cdogs_nnix_pump_video(void)
{
    if (!video_queued)
        return CDOGS_NNIX_OK;
    if (hdmi_frame_pending())
        return CDOGS_NNIX_BUSY;

    enum { HDMI_DEVICE = 1 };
    video_queued = false;
    if (sys_video_present(HDMI_DEVICE, frames[video_slot]) != 0)
        return CDOGS_NNIX_ERROR;
    video_slot = (video_slot + 1) % VIDEO_BUFFER_COUNT;
    return CDOGS_NNIX_OK;
}

static void configure_video(unsigned width, unsigned height)
{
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
    video_scale.width = width;
    video_scale.height = height;
    video_scale.draw_width = right - left;
    video_scale.draw_height = bottom - top;
    video_scale.left = left;
    video_scale.top = top;
    for (unsigned x = 0; x < video_scale.draw_width; ++x)
        video_scale.source_columns[x] = (uint64_t)x * width / video_scale.draw_width;
    for (unsigned y = 0; y < video_scale.draw_height; ++y)
        video_scale.source_rows[y] = (uint64_t)y * height / video_scale.draw_height;
    for (unsigned i = 0; i < VIDEO_BUFFER_COUNT; ++i)
        video_scale.clear[i] = true;
}

enum cdogs_nnix_result cdogs_nnix_present(const uint32_t *pixels, unsigned width, unsigned height,
                                         size_t pitch_pixels)
{
    if (!pixels || !width || !height || pitch_pixels < width ||
        pitch_pixels > SIZE_MAX / sizeof(*pixels) / height)
        return CDOGS_NNIX_ERROR;
    if (width != video_scale.width || height != video_scale.height)
        configure_video(width, height);

    // 표시 중인 버퍼와 전송 대기 버퍼를 제외한 곳에 최신 프레임을 보관한다.
    if (video_scale.clear[video_slot]) {
        memset(frames[video_slot], 0, sizeof frames[video_slot]);
        video_scale.clear[video_slot] = false;
    }
    for (unsigned y = 0; y < video_scale.draw_height; ++y) {
        const uint32_t *source = pixels + video_scale.source_rows[y] * pitch_pixels;
        uint8_t (*target)[RGB_CHANNELS] = frames[video_slot][video_scale.top + y] + video_scale.left;
        for (unsigned x = 0; x < video_scale.draw_width; ++x) {
            uint32_t pixel = source[video_scale.source_columns[x]];
            target[x][0] = (uint8_t)(pixel >> 16);
            target[x][1] = (uint8_t)(pixel >> 8);
            target[x][2] = (uint8_t)pixel;
        }
    }

    video_queued = true;
    return cdogs_nnix_pump_video();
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
