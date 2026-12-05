#include "nnix_backend.h"
#include "panel_buttons.h"

static const struct {
    uint32_t button;
    int command;
} panel_buttons[] = {
#define BUTTON(name, command) {JOY_BTN_##name, command},
    CDOGS_PANEL_BUTTONS(BUTTON)
#undef BUTTON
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

const PlatformInput cdogsPlatformInput = {
    .name = "NNIX",
    .allowSpectating = false,
    .poll = poll_panel,
    .buttonName = CdogsPanelButtonName,
};
