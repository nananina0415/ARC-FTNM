#ifndef _DEVICE_HDMI_H
#define _DEVICE_HDMI_H

#include "types.h"
#include <stdint.h>

// 해상도
#define HDMI_WIDTH  640
#define HDMI_HEIGHT 480

// 4:3 그림이 차지하는 줄 수와 시작 줄. 위아래 남는 줄은 검게 둔다.
// 모니터 스펙(drivers/monitor-<이름>/spec.h, drivers/monitor.cmake)이 MONITOR_PICTURE_HEIGHT를 정하면 그 값을 쓴다.
#ifdef MONITOR_PICTURE_HEIGHT
#define HDMI_PICTURE_HEIGHT MONITOR_PICTURE_HEIGHT
#else
#define HDMI_PICTURE_HEIGHT HDMI_HEIGHT
#endif
#define HDMI_PICTURE_TOP ((HDMI_HEIGHT - HDMI_PICTURE_HEIGHT) / 2)

// HDMI 초기화 (MMIO/DMA 버퍼 설정 포함)
extern void hdmi_init(void);

// RGB 프레임버퍼를 화면에 출력. 성공 0, 미지원 -1
// buf: RGB888, width×height 픽셀
extern int hdmi_present(const uint8_t* buf, int width, int height);

#endif
