#include "controls.h"

static const uint8_t default_bindings[ACTION_COUNT] = {
    [ACTION_ROTATE_CCW] = BIND_A, [ACTION_ROTATE_CW] = BIND_B,
    [ACTION_HOLD] = BIND_C, [ACTION_HARD_DROP] = BIND_STICK_UP
};

void controls_default(Controls *controls)
{
    for (int i = 0; i < ACTION_COUNT; ++i) controls->bindings[i] = default_bindings[i];
}

void controls_assign(Controls *controls, Action action, Binding binding)
{
    const uint8_t previous = controls->bindings[action];
    for (int i = 0; i < ACTION_COUNT; ++i) {
        if (i != (int)action && controls->bindings[i] == binding) controls->bindings[i] = previous;
    }
    controls->bindings[action] = (uint8_t)binding;
}

const uint16_t *controls_action_name(Action action)
{
    static const uint16_t *const names[ACTION_COUNT] = {
        [ACTION_ROTATE_CCW] = u"반시계 회전", [ACTION_ROTATE_CW] = u"시계 회전",
        [ACTION_HOLD] = u"홀드", [ACTION_HARD_DROP] = u"즉시 낙하"
    };
    return names[action];
}

const uint16_t *controls_binding_name(Binding binding)
{
    static const uint16_t *const names[BIND_COUNT] = {
        [BIND_A] = u"A", [BIND_B] = u"B", [BIND_C] = u"C", [BIND_D] = u"D",
        [BIND_W] = u"W", [BIND_X] = u"X", [BIND_Y] = u"Y", [BIND_Z] = u"Z",
        [BIND_STICK_UP] = u"\u2191"
    };
    return names[binding];
}
