#ifndef MONITOR_SPEC_H
#define MONITOR_SPEC_H

// Dell 1708FP: 1280×1024(5:4) 패널. 640×480 입력을 패널 전체로 늘려 표시한다.
#define MONITOR_PANEL_WIDTH  1280
#define MONITOR_PANEL_HEIGHT 1024

// 입력 신호(HDMI 640×480)
#define MONITOR_INPUT_WIDTH  640
#define MONITOR_INPUT_HEIGHT 480

// 입력 중 패널에 보이지 않는 가장자리 화소 수(시험 패턴으로 확인). 위아래는 모두 보인다.
#define MONITOR_HIDDEN_LEFT  1
#define MONITOR_HIDDEN_RIGHT 0

// 4:3 그림이 차지해야 하는 입력 줄 수. 패널에서 4:3 높이(패널 가로 × 3/4)를 입력 줄로 환산한다.
#define MONITOR_PICTURE_HEIGHT (MONITOR_INPUT_HEIGHT * (MONITOR_PANEL_WIDTH * 3 / 4) / MONITOR_PANEL_HEIGHT)

// 레터박스: 입력 가장자리에서 그림을 그리지 않는 화소 수. 그리는 쪽은 왼쪽·위를 시작 위치로, 오른쪽·아래를 멈출 위치로 쓴다.
#define MONITOR_LETTERBOX_TOP    ((MONITOR_INPUT_HEIGHT - MONITOR_PICTURE_HEIGHT) / 2)
#define MONITOR_LETTERBOX_BOTTOM (MONITOR_INPUT_HEIGHT - MONITOR_PICTURE_HEIGHT - MONITOR_LETTERBOX_TOP)
#define MONITOR_LETTERBOX_LEFT   MONITOR_HIDDEN_LEFT
#define MONITOR_LETTERBOX_RIGHT  MONITOR_HIDDEN_RIGHT

#endif
