#ifndef ROGUE_JOYSTICK_H
#define ROGUE_JOYSTICK_H

#include <stdbool.h>

enum rogue_button {
    ROGUE_A = 1 << 0, ROGUE_B = 1 << 1, ROGUE_C = 1 << 2, ROGUE_D = 1 << 3,
    ROGUE_W = 1 << 4, ROGUE_X = 1 << 5, ROGUE_Y = 1 << 6
};
enum rogue_input_context { ROGUE_DUNGEON, ROGUE_INVENTORY, ROGUE_MENU, ROGUE_TEXT_UI, ROGUE_DIRECTION };

static inline int rogue_joystick_action(enum rogue_input_context context, unsigned pressed)
{
    if (pressed & ROGUE_Y)
        return context == ROGUE_DUNGEON ? 'i' : '\t';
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

#endif
