#ifndef HAIKYU_CONTROLS_H
#define HAIKYU_CONTROLS_H

#include "input.h"
#include "platform.h"

enum haikyu_control {
    CONTROL_UP, CONTROL_LEFT, CONTROL_RIGHT, CONTROL_DOWN, CONTROL_ATTACK, CONTROL_SPECIAL, CONTROL_COUNT,
};

enum haikyu_technique {
    TECHNIQUE_DIVE_LEFT, TECHNIQUE_DIVE_RIGHT, TECHNIQUE_BLOCK, TECHNIQUE_COUNT,
};

enum { HAIKYU_ALL_DOUBLE_TAPS = (1u << TECHNIQUE_COUNT) - 1 };

struct haikyu_controls {
    enum haikyu_panel_key keys[CONTROL_COUNT];
    enum haikyu_control chords[TECHNIQUE_COUNT];
    unsigned double_taps;
};

extern const struct haikyu_controls haikyu_default_controls[HAIKYU_PLAYER_COUNT];
extern const enum haikyu_control haikyu_tap_directions[TECHNIQUE_COUNT];
const char *haikyu_panel_label(enum haikyu_panel_key key);
void haikyu_controls_tick(struct haikyu_input_system *input, enum haikyu_player player,
                          const struct haikyu_controls *controls, unsigned held, unsigned pressed,
                          haikyu_milliseconds now);

#endif
