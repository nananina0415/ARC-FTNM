#ifndef ROGUE_PORT_DESKTOP_INPUT_H
#define ROGUE_PORT_DESKTOP_INPUT_H

#include "joystick.h"

static bool inventory_input, direction_input;
static unsigned int held_buttons;

void pixel_panel_inventory(int enabled)
{
    inventory_input = enabled != 0;
}

void pixel_direction_input(int enabled)
{
    direction_input = enabled != 0;
}

static unsigned int desktop_button(SDL_Scancode key)
{
    switch (key) {
    case SDL_SCANCODE_A: return ROGUE_A;
    case SDL_SCANCODE_B: return ROGUE_B;
    case SDL_SCANCODE_C: return ROGUE_C;
    case SDL_SCANCODE_D: return ROGUE_D;
    case SDL_SCANCODE_W: return ROGUE_W;
    case SDL_SCANCODE_X: return ROGUE_X;
    case SDL_SCANCODE_Y: return ROGUE_Y;
    default: return 0;
    }
}

static bool port_input_event(const SDL_Event *event, bool ui, int *action)
{
    *action = 0;
    if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST)
        held_buttons = 0;
    if (event->type != SDL_EVENT_KEY_DOWN && event->type != SDL_EVENT_KEY_UP)
        return false;

    SDL_Scancode key = event->key.scancode;
    unsigned int button = desktop_button(key);
    if (event->type == SDL_EVENT_KEY_UP) {
        held_buttons &= ~button;
        return false;
    }
    if (event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI))
        return false;

    enum rogue_input_context context = ui ? ROGUE_TEXT_UI :
        movement_input ? ROGUE_DUNGEON : direction_input ? ROGUE_DIRECTION :
        inventory_input ? ROGUE_INVENTORY : ROGUE_MENU;
    if (button) {
        held_buttons |= button;
        if (!event->key.repeat)
            *action = rogue_joystick_action(context, button);
        return true;
    }

    int x = (key == SDL_SCANCODE_RIGHT) - (key == SDL_SCANCODE_LEFT);
    int y = (key == SDL_SCANCODE_DOWN) - (key == SDL_SCANCODE_UP);
    if (!x && !y)
        return false;
    if (ui)
        *action = x < 0 ? UI_LEFT : x > 0 ? UI_RIGHT : y < 0 ? UI_UP : UI_DOWN;
    else
        *action = rogue_joystick_direction(context, x, y, held_buttons);
    if (event->key.repeat && (*action == '<' || *action == '>'))
        *action = 0;
    return true;
}

#endif
