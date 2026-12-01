#ifndef _DEVICE_HDMI_H
#define _DEVICE_HDMI_H

#include "types.h"
#include "letterbox.h"
#include <stdbool.h>
#include <stdint.h>

// 해상도
#define HDMI_WIDTH  640
#define HDMI_HEIGHT 480
_Static_assert(HDMI_WIDTH == LETTERBOX_SCREEN_WIDTH && HDMI_HEIGHT == LETTERBOX_SCREEN_HEIGHT, "letterbox screen size");

// 레터박스: 화면 가장자리에서 그림을 그리지 않고 검게 두는 화소 수(device/letterbox.h). 왼쪽·위는 시작 위치, 오른쪽·아래는 멈출 위치로 쓴다.
// 그림 좌표 변환은 letterbox.h의 함수를 쓴다.
#define HDMI_LETTERBOX_LEFT   LETTERBOX_LEFT
#define HDMI_LETTERBOX_TOP    LETTERBOX_TOP
#define HDMI_LETTERBOX_RIGHT  LETTERBOX_RIGHT
#define HDMI_LETTERBOX_BOTTOM LETTERBOX_BOTTOM

// HDMI 초기화 (MMIO/DMA 버퍼 설정 포함)
extern void hdmi_init(void);

// 프레임버퍼 주소 정렬(바이트). HDMI는 프레임을 32바이트 beat로 읽고 주소의 하위 5비트를 버린다.
// 정렬하지 않은 버퍼를 넘기면 화면이 밀려 화소의 R·G·B 바이트가 어긋난다.
// 정적 버퍼는 __attribute__((aligned(HDMI_FRAME_ALIGN)))으로 선언한다.
#define HDMI_FRAME_ALIGN 32

// RGB 프레임버퍼를 화면에 출력. 성공 0, 미지원 -1
// buf: RGB888, width×height 픽셀, HDMI_FRAME_ALIGN 바이트 정렬
extern int hdmi_present(const uint8_t* buf, int width, int height);

// 제출한 프레임이 수직 공백에서 반영되기를 기다리는 동안 참이다.
extern bool hdmi_frame_pending(void);

#endif
