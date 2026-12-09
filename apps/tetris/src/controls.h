#pragma once

#include "utils.h"

// 설정에서 바꿀 수 있는 플레이 동작. 좌우 이동·천천히 내리기(스틱)와 메뉴(P)는 고정이다
typedef enum {
    ACTION_ROTATE_CCW, ACTION_ROTATE_CW, ACTION_HOLD, ACTION_HARD_DROP, ACTION_COUNT
} Action;

// 동작에 붙일 수 있는 입력: 패널 큰 버튼 아랫줄 a b c d, 윗줄 w x y z, 스틱 위
typedef enum {
    BIND_A, BIND_B, BIND_C, BIND_D, BIND_W, BIND_X, BIND_Y, BIND_Z, BIND_STICK_UP, BIND_COUNT
} Binding;

// 조작 배치는 저장하지 않는다. 실행할 때마다 기본 배치로 시작한다
typedef struct {
    uint8_t bindings[ACTION_COUNT];
} Controls;

// 기본 배치: a 반시계 회전, b 시계 회전, c 홀드, 스틱 위 즉시 낙하
void controls_default(Controls *controls);
// 동작에 입력을 할당한다. 그 입력을 쓰던 동작은 이 동작이 쓰던 입력을 받는다
void controls_assign(Controls *controls, Action action, Binding binding);
// 화면에 쓰는 이름
const uint16_t *controls_action_name(Action action);
const uint16_t *controls_binding_name(Binding binding);
