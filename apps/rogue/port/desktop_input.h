#ifndef ROGUE_PORT_DESKTOP_INPUT_H
#define ROGUE_PORT_DESKTOP_INPUT_H

#include "joystick.h"

static bool inventory_input, direction_input;
static unsigned int held_buttons;
static SDL_Joystick *panel_joystick;
static unsigned int previous_panel_buttons;
static int previous_panel_direction;
static uint64_t panel_repeat_at;
static struct rogue_button_repeat panel_button_repeat, keyboard_button_repeat;

enum { PANEL_POLL_MS = 8, PANEL_DEADZONE = 12000 };

static void open_panel(SDL_JoystickID id)
{
    if (!panel_joystick && SDL_GetJoystickVendorForID(id) == 0x0079 &&
        SDL_GetJoystickProductForID(id) == 0x0006)
        panel_joystick = SDL_OpenJoystick(id);
}

static void close_panel(void)
{
    if (panel_joystick)
        SDL_CloseJoystick(panel_joystick);
    panel_joystick = NULL;
    previous_panel_buttons = 0;
    previous_panel_direction = 0;
    panel_button_repeat = (struct rogue_button_repeat){0};
}

static void start_panel_input(void)
{
    static bool started;
    if (started)
        return;
    started = true;
    if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK))
        return;
    int count = 0;
    SDL_JoystickID *ids = SDL_GetJoysticks(&count);
    for (int i = 0; i < count; ++i)
        open_panel(ids[i]);
    SDL_free(ids);
    atexit(close_panel);
}

static enum rogue_input_context desktop_context(bool ui)
{
    return ui ? ROGUE_TEXT_UI :
        movement_input ? ROGUE_DUNGEON : direction_input ? ROGUE_DIRECTION :
        inventory_input ? ROGUE_INVENTORY : ROGUE_MENU;
}

static int poll_panel_input(bool ui)
{
    if (!panel_joystick || !(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS)) {
        previous_panel_buttons = 0;
        previous_panel_direction = 0;
        panel_button_repeat = (struct rogue_button_repeat){0};
        return 0;
    }

    unsigned int buttons = 0;
    for (int button = 0; button < ROGUE_BUTTON_COUNT; ++button)
        if (SDL_GetJoystickButton(panel_joystick, button))
            buttons |= 1u << button;
    unsigned int pressed = buttons & ~previous_panel_buttons;
    previous_panel_buttons = buttons;

    /* 이 HID 패널은 축 0을 세로, 축 1을 가로로 보고한다. */
    int vertical = SDL_GetJoystickAxis(panel_joystick, 0);
    int horizontal = SDL_GetJoystickAxis(panel_joystick, 1);
    int x = (horizontal > PANEL_DEADZONE) - (horizontal < -PANEL_DEADZONE);
    int y = (vertical < -PANEL_DEADZONE) - (vertical > PANEL_DEADZONE);
    enum rogue_input_context context = desktop_context(ui);
    uint64_t now = SDL_GetTicks();
    int action = rogue_joystick_buttons(context, buttons, pressed, now, &panel_button_repeat);
    int direction = rogue_joystick_direction(context, x, y, buttons);
    if (direction != previous_panel_direction) {
        previous_panel_direction = direction;
        panel_repeat_at = now + ROGUE_FIRST_REPEAT_MS;
    } else if (rogue_joystick_direction_repeats(direction) && now >= panel_repeat_at) {
        panel_repeat_at = now + ROGUE_REPEAT_MS;
    } else {
        direction = 0;
    }
    if (action || !ui)
        return action ? action : direction;
    switch (direction) {
    case 'h': return UI_LEFT;
    case 'j': return UI_DOWN;
    case 'k': return UI_UP;
    case 'l': return UI_RIGHT;
    default: return 0;
    }
}

static int poll_desktop_input(bool ui)
{
    int action = poll_panel_input(ui);
    return action ? action : rogue_joystick_buttons(desktop_context(ui), held_buttons, 0,
                                                   SDL_GetTicks(), &keyboard_button_repeat);
}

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
    if (event->type == SDL_EVENT_JOYSTICK_ADDED)
        open_panel(event->jdevice.which);
    if (event->type == SDL_EVENT_JOYSTICK_REMOVED && panel_joystick &&
        SDL_GetJoystickID(panel_joystick) == event->jdevice.which)
        close_panel();
    if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        held_buttons = 0;
        keyboard_button_repeat = (struct rogue_button_repeat){0};
        previous_panel_buttons = 0;
        panel_button_repeat = (struct rogue_button_repeat){0};
    }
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

    enum rogue_input_context context = desktop_context(ui);
    if (button) {
        if (!event->key.repeat && !(held_buttons & button)) {
            held_buttons |= button;
            *action = rogue_joystick_buttons(context, held_buttons, button,
                                            SDL_GetTicks(), &keyboard_button_repeat);
        }
        return true;
    }

    int x = (key == SDL_SCANCODE_RIGHT) - (key == SDL_SCANCODE_LEFT);
    int y = (key == SDL_SCANCODE_DOWN) - (key == SDL_SCANCODE_UP);
    if (!x && !y)
        return false;
    if (context == ROGUE_DUNGEON || context == ROGUE_DIRECTION) {
        const bool *keys = SDL_GetKeyboardState(NULL);
        if (!x)
            x = keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT];
        if (!y)
            y = keys[SDL_SCANCODE_DOWN] - keys[SDL_SCANCODE_UP];
    }
    if (ui)
        *action = x < 0 ? UI_LEFT : x > 0 ? UI_RIGHT : y < 0 ? UI_UP : UI_DOWN;
    else
        *action = rogue_joystick_direction(context, x, y, held_buttons);
    if (event->key.repeat && !ui && !rogue_joystick_direction_repeats(*action))
        *action = 0;
    return true;
}

#endif
