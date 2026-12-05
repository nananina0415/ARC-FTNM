#pragma once

#include <cdogs/platform_input.h>

#define CDOGS_PANEL_BUTTONS(BUTTON) \
	BUTTON(A, CMD_BUTTON1) \
	BUTTON(B, CMD_BUTTON2) \
	BUTTON(C, CMD_GRENADE) \
	BUTTON(D, CMD_STRAFE) \
	BUTTON(P, CMD_ESC) \
	BUTTON(M, CMD_MAP)

static inline const char *CdogsPanelButtonName(const int command)
{
	switch (command)
	{
#define BUTTON(name, value) case value: return #name;
	CDOGS_PANEL_BUTTONS(BUTTON)
#undef BUTTON
	default: return "?";
	}
}
