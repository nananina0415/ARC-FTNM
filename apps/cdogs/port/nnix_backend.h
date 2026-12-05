#ifndef CDOGS_NNIX_BACKEND_H
#define CDOGS_NNIX_BACKEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "device/audio.h"
#include "device/usb.h"

enum cdogs_nnix_result {
    CDOGS_NNIX_ERROR = -1,
    CDOGS_NNIX_OK = 0,
    CDOGS_NNIX_BUSY = 1,
};

struct cdogs_nnix_input {
    int16_t axis_x;
    int16_t axis_y;
    uint32_t held;
    uint32_t pressed;
    uint32_t released;
};

/* 최종 합성된 0xAARRGGBB 픽셀을 받는다. pitch_pixels는 한 줄의 uint32_t 원소 수다.
 * 화면 비율을 유지해 HDMI 그림 영역 가운데에 표시한다. 반환하면 원본 프레임은 재사용할 수 있다.
 * BUSY인 프레임은 버퍼에 남겨 두고, 이후 cdogs_nnix_pump_video에서 제출한다. */
enum cdogs_nnix_result cdogs_nnix_present(const uint32_t *pixels, unsigned width, unsigned height,
                                         size_t pitch_pixels);
enum cdogs_nnix_result cdogs_nnix_pump_video(void);

/* 처음에는 *input을 0으로 초기화한다. 버튼은 JOY_BTN_* 비트이며 축은 16비트 범위로 환산한다.
 * 짧게 눌렀다 놓은 P 버튼은 pressed에 한 번만 포함한다.
 * 장치가 없으면 false를 반환하고 축과 held를 비우며 직전 버튼을 released에 표시한다. */
bool cdogs_nnix_poll_input(struct cdogs_nnix_input *input);

/* 디코딩된 AUDIO_SAMPLE_RATE Hz의 16비트 스테레오 PCM을 L,R 교차 순서로 받는다.
 * frames는 1~AUDIO_BUF_SAMPLES이며, 마지막 짧은 블록은 무음으로 채운다.
 * OK일 때만 블록이 제출된다. BUSY이면 같은 블록을 다시 시도할 수 있다.
 * ERROR는 잘못된 인자 또는 장치 미지원이다. 반환하면 원본 PCM은 재사용할 수 있다. */
enum cdogs_nnix_result cdogs_nnix_submit_pcm(const int16_t *samples, size_t frames);
bool cdogs_nnix_pcm_ready(void);
uint64_t cdogs_nnix_time_us(void);

#endif
