#include "controls.h"

#define DEFAULT_CHORDS { \
    [TECHNIQUE_DIVE_LEFT] = CONTROL_LEFT, [TECHNIQUE_DIVE_RIGHT] = CONTROL_RIGHT, [TECHNIQUE_BLOCK] = CONTROL_UP, \
}

const enum haikyu_control haikyu_tap_directions[TECHNIQUE_COUNT] = DEFAULT_CHORDS;

const struct haikyu_controls haikyu_default_controls[HAIKYU_PLAYER_COUNT] = {
    [HAIKYU_PLAYER_LEFT] = {
        .keys = {
            [CONTROL_UP] = HAIKYU_PANEL_UP, [CONTROL_LEFT] = HAIKYU_PANEL_LEFT,
            [CONTROL_RIGHT] = HAIKYU_PANEL_RIGHT, [CONTROL_DOWN] = HAIKYU_PANEL_DOWN,
            [CONTROL_ATTACK] = HAIKYU_PANEL_A, [CONTROL_SPECIAL] = HAIKYU_PANEL_W,
        },
        .chords = DEFAULT_CHORDS,
        .double_taps = HAIKYU_ALL_DOUBLE_TAPS,
    },
    [HAIKYU_PLAYER_RIGHT] = {
        .keys = {
            [CONTROL_UP] = HAIKYU_PANEL_Y, [CONTROL_LEFT] = HAIKYU_PANEL_B,
            [CONTROL_RIGHT] = HAIKYU_PANEL_D, [CONTROL_DOWN] = HAIKYU_PANEL_C,
            [CONTROL_ATTACK] = HAIKYU_PANEL_Z, [CONTROL_SPECIAL] = HAIKYU_PANEL_X,
        },
        .chords = DEFAULT_CHORDS,
        .double_taps = HAIKYU_ALL_DOUBLE_TAPS,
    },
};

const char *haikyu_panel_label(enum haikyu_panel_key key)
{
    static const char *const labels[HAIKYU_PANEL_KEY_COUNT] = {
        [HAIKYU_PANEL_NONE] = "—",
        [HAIKYU_PANEL_UP] = "↑", [HAIKYU_PANEL_DOWN] = "↓", [HAIKYU_PANEL_LEFT] = "←", [HAIKYU_PANEL_RIGHT] = "→",
        [HAIKYU_PANEL_A] = "A", [HAIKYU_PANEL_B] = "B", [HAIKYU_PANEL_C] = "C", [HAIKYU_PANEL_D] = "D",
        [HAIKYU_PANEL_W] = "W", [HAIKYU_PANEL_X] = "X", [HAIKYU_PANEL_Y] = "Y", [HAIKYU_PANEL_Z] = "Z",
        [HAIKYU_PANEL_M] = "M", [HAIKYU_PANEL_P] = "P",
    };
    return labels[key];
}

void haikyu_controls_tick(struct haikyu_input_system *input, enum haikyu_player player,
                          const struct haikyu_controls *controls, unsigned held, unsigned pressed,
                          haikyu_milliseconds now)
{
    static const struct {
        enum haikyu_control control;
        enum haikyu_button normal;
    } directions[] = {
        {CONTROL_UP, HAIKYU_BUTTON_UP},
        {CONTROL_LEFT, HAIKYU_BUTTON_LEFT},
        {CONTROL_RIGHT, HAIKYU_BUTTON_RIGHT},
        {CONTROL_DOWN, HAIKYU_BUTTON_DOWN},
    };
    static const enum haikyu_button double_buttons[] = {
        [CONTROL_UP] = HAIKYU_BUTTON_DOUBLE_UP,
        [CONTROL_LEFT] = HAIKYU_BUTTON_DOUBLE_LEFT,
        [CONTROL_RIGHT] = HAIKYU_BUTTON_DOUBLE_RIGHT,
    };
    for (unsigned i = 0; i < TECHNIQUE_COUNT; ++i)
        haikyu_input_disable_double(input, player, double_buttons[haikyu_tap_directions[i]],
                                    !(controls->double_taps & (1u << i)));
    haikyu_input_disable_double(input, player, HAIKYU_BUTTON_DOUBLE_DOWN, true);

    unsigned keys = held | pressed;
    bool special = keys & (1u << controls->keys[CONTROL_SPECIAL]);
    unsigned wanted = 0;
    bool skip_tap = false;
    for (unsigned i = 0; i < sizeof directions / sizeof *directions; ++i) {
        unsigned key = 1u << controls->keys[directions[i].control];
        if (!(keys & key))
            continue;
        enum haikyu_button button = directions[i].normal;
        if (special)
            for (unsigned technique = 0; technique < TECHNIQUE_COUNT; ++technique)
                if (!(controls->double_taps & (1u << technique)) && controls->chords[technique] == directions[i].control) {
                    button = double_buttons[haikyu_tap_directions[technique]];
                    break;
                }
        wanted = 1u << button;
        /* 우선순위가 바뀌어 이미 누르고 있던 방향이 선택될 때는 더블탭으로 세지 않는다. */
        skip_tap = (button != directions[i].normal || !(pressed & key)) && !(input->down[player] & wanted);
        break;
    }
    if ((!special || !wanted) && (keys & (1u << controls->keys[CONTROL_ATTACK])))
        wanted |= 1u << HAIKYU_BUTTON_ACTION;

    unsigned previous = input->down[player];
    for (enum haikyu_button button = HAIKYU_BUTTON_UP; button < HAIKYU_BUTTON_COUNT; ++button)
        if ((previous & ~wanted) & (1u << button))
            haikyu_input_set_button(input, player, button, false, now);
    if (skip_tap)
        input->taps[player].active = false;
    for (enum haikyu_button button = HAIKYU_BUTTON_UP; button < HAIKYU_BUTTON_COUNT; ++button)
        if ((wanted & ~previous) & (1u << button))
            haikyu_input_set_button(input, player, button, true, now);
    if (skip_tap)
        input->taps[player].active = false;
}
