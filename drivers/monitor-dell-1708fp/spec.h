#ifndef MONITOR_SPEC_H
#define MONITOR_SPEC_H

// Dell 1708FP: 1280×1024(5:4) 패널. 640×480 입력을 패널 전체로 늘려 표시하고, 입력의 왼쪽 1화소(x=0)는 보이지 않는다.
#define MONITOR_PANEL_WIDTH  1280
#define MONITOR_PANEL_HEIGHT 1024

// 입력 신호(HDMI 640×480)
#define MONITOR_INPUT_WIDTH  640
#define MONITOR_INPUT_HEIGHT 480

// 4:3 그림이 차지해야 하는 입력 줄 수. 패널에서 4:3 높이(패널 가로 × 3/4)를 입력 줄로 환산한다. 이 모니터에서는 450줄이다.
#define MONITOR_PICTURE_HEIGHT (MONITOR_INPUT_HEIGHT * (MONITOR_PANEL_WIDTH * 3 / 4) / MONITOR_PANEL_HEIGHT)

#endif
