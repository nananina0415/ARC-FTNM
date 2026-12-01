#ifndef _DEVICE_FRAME_H
#define _DEVICE_FRAME_H

#include "types.h"
#include "hdmi.h"
#include <stdint.h>

// 프레임 변환기(FPGA 내부, mmix-fpga/pseudo/frame/frame.pseudo).
// 앱이 원본 창(블록 RAM)에 그린 8비트 화면을 팔레트로 HDMI 크기의 RGB 프레임으로 바꿔 출력 버퍼에 쓰고 화면을 바꾼다.
// 가로는 2배, 세로는 레터박스 안 높이에 맞춰 늘린다. 레터박스는 device/hdmi.h의 HDMI_LETTERBOX_*다.
#define FRAME_SCREEN_WIDTH  320
#define FRAME_SCREEN_HEIGHT 200
// 글자 마스크 창: 줄 y가 y × FRAME_MASK_STRIDE부터, 바이트 b의 비트 i가 화소 8b+i. 1인 화소는 변환기가 쓰지 않는다
#define FRAME_MASK_STRIDE   128

// 장치를 찾고 출력 버퍼 3개를 잡는다. 성공 0, 장치가 없거나 메모리가 없으면 -1
extern int frame_init(void);

// 원본 창(FRAME_SCREEN_WIDTH × FRAME_SCREEN_HEIGHT 바이트)과 글자 마스크 창
extern uint8_t* frame_screen(void);
extern uint8_t* frame_mask(void);

// 변환기가 다음 프레임을 받을 수 있을 때까지 기다리고 다음 출력 버퍼(HDMI_WIDTH × HDMI_HEIGHT × 3바이트)를 돌려준다.
// 이 버퍼는 지금 화면에 쓰이지 않는다. 글자는 여기에 그리고 마스크 창에 표시한다
extern uint8_t* frame_target(void);

// 팔레트(256 × RGB 바이트)를 넘기고 변환을 시작한다. 원본 창 복사가 끝나면 돌아온다.
// 그 뒤 변환·출력 버퍼 쓰기·화면 전환은 변환기가 한다
extern void frame_present(const uint8_t* palette);

#endif
