#ifndef NNIX_PI_VIDEO_H
#define NNIX_PI_VIDEO_H

// 8비트 화면(sys_video_indexed_*)의 프레임 변환이 그림을 그리지 않고 검게 둘 가장자리 화소 수.
// FPGA에서는 커널 드라이버가 HDMI_LETTERBOX_*로 변환기에 정하는 값이다. 왼쪽·위는 시작 위치, 오른쪽·아래는 멈출 위치다
void nnix_pi_video_letterbox(unsigned left, unsigned top, unsigned right, unsigned bottom);

#endif
