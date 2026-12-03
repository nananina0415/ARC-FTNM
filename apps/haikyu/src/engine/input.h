#ifndef HAIKYU_INPUT_H
#define HAIKYU_INPUT_H

#include "browser_api.h"

enum haikyu_player { HAIKYU_PLAYER_LEFT, HAIKYU_PLAYER_RIGHT, HAIKYU_PLAYER_COUNT };
enum haikyu_button {
    HAIKYU_BUTTON_UP, HAIKYU_BUTTON_DOWN, HAIKYU_BUTTON_LEFT, HAIKYU_BUTTON_RIGHT,
    HAIKYU_BUTTON_ACTION, HAIKYU_BUTTON_CONFIRM,
    HAIKYU_BUTTON_DOUBLE_UP, HAIKYU_BUTTON_DOUBLE_DOWN, HAIKYU_BUTTON_DOUBLE_LEFT, HAIKYU_BUTTON_DOUBLE_RIGHT,
    HAIKYU_BUTTON_COUNT
};

struct haikyu_inputs {
    unsigned buttons[HAIKYU_PLAYER_COUNT];
};

struct haikyu_pending_tap {
    enum haikyu_button button;
    haikyu_milliseconds time;
    bool active, released;
};

struct haikyu_input_system {
    unsigned down[HAIKYU_PLAYER_COUNT];
    unsigned held[HAIKYU_PLAYER_COUNT];
    unsigned pulses[HAIKYU_PLAYER_COUNT];
    unsigned disabled_doubles[HAIKYU_PLAYER_COUNT];
    struct haikyu_pending_tap taps[HAIKYU_PLAYER_COUNT];
};

struct haikyu_key_binding {
    const char *code;
    enum haikyu_player player;
    enum haikyu_button button;
};

/* 키 또는 조이스틱의 눌림·해제 전이를 기록한다. 같은 눌림을 중복 전달해도 타이머는 갱신되지 않는다. */
void haikyu_input_set_button(struct haikyu_input_system *system, enum haikyu_player player,
                             enum haikyu_button button, bool down, haikyu_milliseconds now);
void haikyu_input_disable_double(struct haikyu_input_system *system, enum haikyu_player player,
                                 enum haikyu_button button, bool disabled);
void haikyu_input_key_event(struct haikyu_input_system *system, const struct haikyu_event *event,
                            const struct haikyu_key_binding *bindings, size_t count, haikyu_milliseconds now);
/* 더블탭과 전용 다이빙·블로킹 키는 한 틱 동안만 전달된다. */
struct haikyu_inputs haikyu_input_take_tick(struct haikyu_input_system *system);

#endif
