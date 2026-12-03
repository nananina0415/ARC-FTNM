#include "nnix_backend.h"
#include "platform_input.h"

static const struct {
    uint32_t button;
    int command;
    const char *name;
} panel_buttons[] = {
    {JOY_BTN_A, CMD_STRAFE, "A"},
    {JOY_BTN_W, CMD_BUTTON1, "W"},
    {JOY_BTN_X, CMD_BUTTON2, "X"},
    {JOY_BTN_Y, CMD_GRENADE, "Y"},
    {JOY_BTN_P, CMD_ESC, "P"},
    {JOY_BTN_M, CMD_MAP, "M"},
};

static bool poll_panel(int *cmd)
{
    static struct cdogs_nnix_input input;
    *cmd = 0;
    if (!cdogs_nnix_poll_input(&input))
        return false;

    enum { DEADZONE = 16384 };
    if (input.axis_x < -DEADZONE) *cmd |= CMD_LEFT;
    if (input.axis_x > DEADZONE) *cmd |= CMD_RIGHT;
    if (input.axis_y < -DEADZONE) *cmd |= CMD_UP;
    if (input.axis_y > DEADZONE) *cmd |= CMD_DOWN;

    uint32_t buttons = input.held | input.pressed;
    for (size_t i = 0; i < sizeof panel_buttons / sizeof *panel_buttons; ++i)
        if (buttons & panel_buttons[i].button)
            *cmd |= panel_buttons[i].command;
    return true;
}

static const char *panel_button_name(int cmd)
{
    for (size_t i = 0; i < sizeof panel_buttons / sizeof *panel_buttons; ++i)
        if (cmd == panel_buttons[i].command)
            return panel_buttons[i].name;
    return "?";
}

const PlatformInput cdogsPlatformInput = {
    .name = "NNIX",
    .allowSpectating = false,
    .poll = poll_panel,
    .buttonName = panel_button_name,
};
