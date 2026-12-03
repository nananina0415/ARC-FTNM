#ifndef HAIKYU_BACKEND_H
#define HAIKYU_BACKEND_H

#include "platform.h"

#ifdef HAIKYU_WINDOWS
#include "engine.h"
#define HAIKYU_SCREEN_WIDTH HAIKYU_VIEW_WIDTH
#define HAIKYU_SCREEN_HEIGHT HAIKYU_VIEW_HEIGHT
#define HAIKYU_PICTURE_WIDTH HAIKYU_SCREEN_WIDTH
#define HAIKYU_PICTURE_HEIGHT HAIKYU_SCREEN_HEIGHT
#define HAIKYU_PICTURE_LEFT 0
#define HAIKYU_PICTURE_TOP 0
#define HAIKYU_FILE_ROOT ""
#define HAIKYU_BUFFER_ALIGN 32
#define AUDIO_BUF_BYTES (AUDIO_BUF_SAMPLES * AUDIO_CHANNELS * (AUDIO_BITS / 8))
#else
#include "device/audio.h"
#include "device/hdmi.h"
#define HAIKYU_SCREEN_WIDTH HDMI_WIDTH
#define HAIKYU_SCREEN_HEIGHT HDMI_HEIGHT
#define HAIKYU_PICTURE_WIDTH LETTERBOX_PICTURE_WIDTH
#define HAIKYU_PICTURE_HEIGHT LETTERBOX_PICTURE_HEIGHT
#define HAIKYU_PICTURE_LEFT LETTERBOX_LEFT
#define HAIKYU_PICTURE_TOP LETTERBOX_TOP
#define HAIKYU_FILE_ROOT "/"
#define HAIKYU_BUFFER_ALIGN HDMI_FRAME_ALIGN
#endif

#define HAIKYU_RGB_CHANNELS 3
#define HAIKYU_PANEL_BIT(key) (1u << (key))

/* 프레임은 RGB888이며, 제출이 성공하면 반환 시점에 직전 출력 버퍼를 다시 쓸 수 있다. */
bool haikyu_backend_present(const void *pixels);
unsigned haikyu_backend_panel_state(void);
void haikyu_backend_idle(void);
void haikyu_backend_audio_idle(void);
bool haikyu_backend_audio_ready(haikyu_milliseconds now);
void haikyu_backend_audio_write(const int16_t *samples, size_t bytes);

#endif
