#include "panel_input.h"

static SDL_Joystick* controller;
static unsigned char keyboard_keys[256];

static void SDL_OpenPanel(SDL_JoystickID id)
{
    if (controller || SDL_GetJoystickVendorForID(id) != 0x0079 ||
        SDL_GetJoystickProductForID(id) != 0x0006)
        return;

    controller = SDL_OpenJoystick(id);
    if (controller)
    {
        printf("Joystick: %s (0079:0006)\n", SDL_GetJoystickName(controller));
        fflush(stdout);
    }
}

static int SDL_StartPlatformInput(void)
{
    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK))
    {
        int count = 0;
        SDL_JoystickID* ids = SDL_GetJoysticks(&count);
        for (int i = 0; i < count; ++i)
            SDL_OpenPanel(ids[i]);
        SDL_free(ids);
    }
    return DOOM_FLAG_HIDE_MOUSE_OPTIONS;
}

static void SDL_PlatformKey(doom_key_t key, bool down)
{
    Panel_SetKey(keyboard_keys, panel_keys, key, down);
}

static void SDL_PlatformInputEvent(const SDL_Event* event)
{
    switch (event->type)
    {
        case SDL_EVENT_JOYSTICK_ADDED:
            SDL_OpenPanel(event->jdevice.which);
            break;
        case SDL_EVENT_JOYSTICK_REMOVED:
            if (controller && SDL_GetJoystickID(controller) == event->jdevice.which)
            {
                SDL_CloseJoystick(controller);
                controller = NULL;
            }
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            for (int key = 0; key < 256; ++key)
                Panel_SetKey(keyboard_keys, panel_keys, key, false);
            break;
    }
}

static void SDL_PollPlatformInput(SDL_Window* window)
{
    uint32_t input = 0;
    if (controller && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS))
    {
        // SDL 버튼 번호는 아케이드 패널의 HID 비트 순서다.
        for (int button = 0; (1u << button) <= PANEL_P; ++button)
            if (SDL_GetJoystickButton(controller, button))
                input |= 1u << button;

        // 이 패널의 HID X축은 위쪽, Y축은 오른쪽으로 밀면 증가한다.
        const int deadzone = 12000;
        int vertical = SDL_GetJoystickAxis(controller, 0);
        int horizontal = SDL_GetJoystickAxis(controller, 1);
        if (horizontal < -deadzone) input |= PANEL_STICK_LEFT;
        if (horizontal >  deadzone) input |= PANEL_STICK_RIGHT;
        if (vertical >  deadzone) input |= PANEL_STICK_UP;
        if (vertical < -deadzone) input |= PANEL_STICK_DOWN;
    }
    Panel_Update(input, keyboard_keys);
}

static void SDL_StopPlatformInput(void)
{
    if (controller)
        SDL_CloseJoystick(controller);
}
