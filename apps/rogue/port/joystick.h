#ifndef ROGUE_JOYSTICK_H
#define ROGUE_JOYSTICK_H

#include <stdbool.h>
#include <stdint.h>

enum rogue_button {
    ROGUE_A = 1 << 0, ROGUE_B = 1 << 1, ROGUE_C = 1 << 2, ROGUE_D = 1 << 3,
    ROGUE_W = 1 << 4, ROGUE_X = 1 << 5, ROGUE_Y = 1 << 6
};
enum rogue_input_context { ROGUE_DUNGEON, ROGUE_INVENTORY, ROGUE_MENU, ROGUE_TEXT_UI, ROGUE_DIRECTION };
enum { ROGUE_BUTTON_COUNT = 7, ROGUE_FIRST_REPEAT_MS = 240, ROGUE_REPEAT_MS = 100 };

struct rogue_button_repeat {
    enum rogue_input_context context;
    uint64_t next_at[ROGUE_BUTTON_COUNT];
};

static inline int rogue_joystick_action(enum rogue_input_context context, unsigned pressed)
{
    if (pressed & ROGUE_Y)
        return '\t';
    if (context == ROGUE_DUNGEON) {
        if (pressed & ROGUE_A) return 'a';
        if (pressed & ROGUE_D) return '.';
        if (pressed & ROGUE_W) return ',';
        if (pressed & ROGUE_X) return 's';
    } else if (context == ROGUE_INVENTORY) {
        if (pressed & ROGUE_A) return '\n';
        if (pressed & ROGUE_B) return 't';
        if (pressed & ROGUE_C) return 'c';
        if (pressed & ROGUE_D) return 'd';
    } else {
        if (pressed & ROGUE_A) return '\n';
        if (pressed & ROGUE_B) return 27;
    }
    return 0;
}

static inline int rogue_joystick_direction(enum rogue_input_context context, int x, int y, unsigned held)
{
    if (context == ROGUE_DUNGEON && (held & ROGUE_C))
        return y < 0 ? '<' : y > 0 ? '>' : 0;

    static const char directions[3][3] = {{'y','k','u'}, {'h',0,'l'}, {'b','j','n'}};
    if (context != ROGUE_DUNGEON && context != ROGUE_DIRECTION)
        return directions[y + 1][y ? 1 : x + 1];
    int direction = directions[y + 1][x + 1];
    return context == ROGUE_DUNGEON && direction && (held & ROGUE_B) ? direction - 'a' + 'A' : direction;
}

static inline int rogue_joystick_buttons(enum rogue_input_context context, unsigned held,
                                        unsigned pressed, uint64_t now, struct rogue_button_repeat *repeat)
{
    /* 화면을 열 때 사용한 버튼이 새 화면의 동작까지 실행하지 않도록 반복을 끊는다. */
    if (repeat->context != context)
        *repeat = (struct rogue_button_repeat){ .context = context };

    unsigned ready = 0;
    for (int index = 0; index < ROGUE_BUTTON_COUNT; ++index) {
        unsigned button = 1u << index;
        uint64_t *next_at = &repeat->next_at[index];
        if (!(held & button))
            *next_at = 0;
        else if (pressed & button)
            *next_at = now + ROGUE_FIRST_REPEAT_MS;
        else if (*next_at && now >= *next_at)
            ready |= button;
    }
    int action = rogue_joystick_action(context, pressed);
    if (action)
        return action;

    action = rogue_joystick_action(context, ready);
    if (action)
        for (int index = 0; index < ROGUE_BUTTON_COUNT; ++index) {
            unsigned button = 1u << index;
            if ((ready & button) && rogue_joystick_action(context, button) == action) {
                repeat->next_at[index] = now + ROGUE_REPEAT_MS;
                break;
            }
        }
    return action;
}

static inline bool rogue_joystick_direction_repeats(int direction)
{
    /* 달리기나 계단 동작은 같은 방향을 유지하는 동안 다시 시작하지 않는다. */
    return direction >= 'a' && direction <= 'z';
}

#endif
