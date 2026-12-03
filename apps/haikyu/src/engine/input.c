#include <string.h>
#include "input.h"

enum { DOUBLE_TAP_MS = 500, SHIFT_KEY_CODE = 16 };

static bool button_valid(enum haikyu_player player, enum haikyu_button button)
{
    return (unsigned)player < HAIKYU_PLAYER_COUNT && (unsigned)button < HAIKYU_BUTTON_COUNT;
}

void haikyu_input_set_button(struct haikyu_input_system *system, enum haikyu_player player,
                             enum haikyu_button button, bool down, haikyu_milliseconds now)
{
    if (!button_valid(player, button))
        return;
    unsigned bit = 1u << button;
    if (down == ((system->down[player] & bit) != 0))
        return;

    bool matches = system->has_pending_tap && system->pending_player == player &&
                   system->pending_button == button;
    if (!down) {
        system->down[player] &= ~bit;
        system->held[player] &= ~bit;
        if (matches)
            system->released = true;
        return;
    }

    system->down[player] |= bit;
    if (button >= HAIKYU_BUTTON_DOUBLE_UP) {
        system->pulses[player] |= bit;
        return;
    }
    if (button <= HAIKYU_BUTTON_RIGHT) {
        unsigned double_bit = 1u << (HAIKYU_BUTTON_DOUBLE_UP + button);
        if (!(system->disabled_doubles[player] & double_bit) &&
            matches && system->released && now - system->pending_time <
            (haikyu_milliseconds)DOUBLE_TAP_MS * HAIKYU_NUMBER_ONE) {
            system->pulses[player] |= double_bit;
            system->has_pending_tap = false;
            return;
        }
    }

    system->held[player] |= bit;
    system->pending_player = player;
    system->pending_button = button;
    system->pending_time = now;
    system->has_pending_tap = true;
    system->released = false;
}

void haikyu_input_disable_double(struct haikyu_input_system *system, enum haikyu_player player,
                                 enum haikyu_button button, bool disabled)
{
    if (!button_valid(player, button) || button < HAIKYU_BUTTON_DOUBLE_UP)
        return;
    unsigned bit = 1u << button;
    if (disabled)
        system->disabled_doubles[player] |= bit;
    else
        system->disabled_doubles[player] &= ~bit;
}

void haikyu_input_key_event(struct haikyu_input_system *system, const struct haikyu_event *event,
                            const struct haikyu_key_binding *bindings, size_t count, haikyu_milliseconds now)
{
    if ((event->type != HAIKYU_KEYDOWN && event->type != HAIKYU_KEYUP) || !event->data.keyboard.code)
        return;
    const struct haikyu_key_binding *normal = NULL;
    const struct haikyu_key_binding *direct = NULL;
    const struct haikyu_key_binding *right_shift = NULL;
    bool ambiguous_shift = event->data.keyboard.key_code == SHIFT_KEY_CODE && event->data.keyboard.location == 0;
    for (size_t i = 0; i < count; ++i) {
        const struct haikyu_key_binding *binding = &bindings[i];
        if (!binding->code)
            continue;
        bool matches = strcmp(binding->code, event->data.keyboard.code) == 0;
        if (binding->button >= HAIKYU_BUTTON_DOUBLE_UP) {
            if (matches)
                direct = binding;
        } else {
            if (matches)
                normal = binding;
            if (ambiguous_shift && strcmp(binding->code, "ShiftRight") == 0)
                right_shift = binding;
        }
    }
    const struct haikyu_key_binding *binding = direct ? direct : right_shift ? right_shift : normal;
    if (binding)
        haikyu_input_set_button(system, binding->player, binding->button, event->type == HAIKYU_KEYDOWN, now);
}

struct haikyu_inputs haikyu_input_take_tick(struct haikyu_input_system *system)
{
    struct haikyu_inputs inputs;
    for (unsigned i = 0; i < HAIKYU_PLAYER_COUNT; ++i) {
        inputs.buttons[i] = system->held[i] | system->pulses[i];
        system->pulses[i] = 0;
    }
    return inputs;
}
