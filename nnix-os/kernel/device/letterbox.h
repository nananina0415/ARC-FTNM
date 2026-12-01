#ifndef _DEVICE_LETTERBOX_H
#define _DEVICE_LETTERBOX_H

// 레터박스 좌표 변환. 앱은 화면 전체(LETTERBOX_SCREEN_WIDTH × LETTERBOX_SCREEN_HEIGHT) 논리 좌표로 그리고,
// 이 함수들로 모니터에서 보이는 그림 영역(레터박스 안) 화면 좌표로 옮긴다.
// 다른 헤더에 기대지 않는 static inline 함수뿐이라 Windows 빌드에서도 include한다(그때는 레터박스가 없다).
//
// 모니터 스펙(drivers/monitor-<이름>/spec.h, drivers/monitor.cmake)이 MONITOR_LETTERBOX_*를 정하면 그 값을 쓰고,
// 없으면 0이다. 왼쪽·위는 시작 위치, 오른쪽·아래는 멈출 위치다.

// 화면(HDMI 입력) 크기. device/hdmi.h의 HDMI_WIDTH·HDMI_HEIGHT와 같다(hdmi.h에서 확인한다)
#define LETTERBOX_SCREEN_WIDTH  640
#define LETTERBOX_SCREEN_HEIGHT 480

#ifdef MONITOR_LETTERBOX_TOP
#define LETTERBOX_LEFT   MONITOR_LETTERBOX_LEFT
#define LETTERBOX_TOP    MONITOR_LETTERBOX_TOP
#define LETTERBOX_RIGHT  MONITOR_LETTERBOX_RIGHT
#define LETTERBOX_BOTTOM MONITOR_LETTERBOX_BOTTOM
#else
#define LETTERBOX_LEFT   0
#define LETTERBOX_TOP    0
#define LETTERBOX_RIGHT  0
#define LETTERBOX_BOTTOM 0
#endif

// 그림 영역 크기
#define LETTERBOX_PICTURE_WIDTH  (LETTERBOX_SCREEN_WIDTH - LETTERBOX_LEFT - LETTERBOX_RIGHT)
#define LETTERBOX_PICTURE_HEIGHT (LETTERBOX_SCREEN_HEIGHT - LETTERBOX_TOP - LETTERBOX_BOTTOM)

// 그림 영역이 화면보다 작으면 논리 좌표를 줄여 옮긴다. 이때 논리 화소 여러 개가 화면 화소 하나에 모인다.
typedef enum {
    LETTERBOX_MERGE,  // 기본. 길이가 있는 구간은 화면에서 최소 1화소를 차지한다. 모이는 화소는 겹쳐 그려져 줄·열이 통째로 빠지지 않는다
    LETTERBOX_DROP,   // 비례대로만 옮긴다. 화면 화소에 못 미치는 구간은 0화소가 되어 빠진다(큰 면을 정확한 크기로 그릴 때)
} letterbox_mode_t;

// 논리 좌표 하나를 화면 좌표로
static inline int letterbox_x(int x) { return LETTERBOX_LEFT + x * LETTERBOX_PICTURE_WIDTH / LETTERBOX_SCREEN_WIDTH; }
static inline int letterbox_y(int y) { return LETTERBOX_TOP + y * LETTERBOX_PICTURE_HEIGHT / LETTERBOX_SCREEN_HEIGHT; }

// 논리 구간 [start, start + length)가 차지하는 화면 구간 [*first, *end)
static inline void letterbox_span(int start, int length, int offset, int picture, int screen,
                                  letterbox_mode_t mode, int* first, int* end) {
    *first = offset + start * picture / screen;
    *end = offset + (start + length) * picture / screen;
    if (mode == LETTERBOX_MERGE && length > 0 && *end <= *first) *end = *first + 1;
}

// 논리 사각형의 가로 구간 [x, x + width)과 세로 구간 [y, y + height)를 화면 구간으로
static inline void letterbox_cols(int x, int width, letterbox_mode_t mode, int* left, int* right) {
    letterbox_span(x, width, LETTERBOX_LEFT, LETTERBOX_PICTURE_WIDTH, LETTERBOX_SCREEN_WIDTH, mode, left, right);
}
static inline void letterbox_rows(int y, int height, letterbox_mode_t mode, int* top, int* bottom) {
    letterbox_span(y, height, LETTERBOX_TOP, LETTERBOX_PICTURE_HEIGHT, LETTERBOX_SCREEN_HEIGHT, mode, top, bottom);
}

#endif
