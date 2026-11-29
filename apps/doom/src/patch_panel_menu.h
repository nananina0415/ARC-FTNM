extern int doom_panel_stick_strafe;

static void M_PanelStick(int choice)
{
    if (doom_panel_stick_strafe == choice)
        return;
    doom_panel_stick_strafe = choice;
    M_SaveDefaults();
}

static void M_DrawPanelStick(int x, int y)
{
    M_WriteText(x, y, PANEL_STICK_SETTING);
    M_WriteText(x + 112, y, doom_panel_stick_strafe ? PANEL_STICK_STRAFE : PANEL_STICK_TURN);
}
