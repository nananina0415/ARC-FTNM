// 저장과 기록 이름에 사용할 수 있는 ASCII 문자만 제공한다.
static const char panel_text_keys[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_";

enum
{
    PANEL_TEXT_COLUMNS = 10,
    PANEL_TEXT_KEY_COUNT = sizeof(panel_text_keys) - 1,
    PANEL_TEXT_ROWS = (PANEL_TEXT_KEY_COUNT + PANEL_TEXT_COLUMNS - 1) / PANEL_TEXT_COLUMNS,
    PANEL_TEXT_SELECT_KEY = 0x80
};

static int panel_text_selection;

static void PanelTextEntry_Begin(void)
{
    panel_text_selection = 0;
}

static void PanelTextEntry_Move(int horizontal, int vertical)
{
    int row = (panel_text_selection / PANEL_TEXT_COLUMNS + vertical + PANEL_TEXT_ROWS) %
              PANEL_TEXT_ROWS;
    int first = row * PANEL_TEXT_COLUMNS;
    int columns = PANEL_TEXT_KEY_COUNT - first;
    if (columns > PANEL_TEXT_COLUMNS)
        columns = PANEL_TEXT_COLUMNS;
    int column = panel_text_selection % PANEL_TEXT_COLUMNS;
    if (column >= columns)
        column = columns - 1;
    panel_text_selection = first + (column + horizontal + columns) % columns;
}

static int PanelTextEntry_Key(int key, const doom_char_t* text)
{
    switch (key)
    {
        case KEY_LEFTARROW:
            PanelTextEntry_Move(-1, 0);
            return 0;
        case KEY_RIGHTARROW:
            PanelTextEntry_Move(1, 0);
            return 0;
        case KEY_UPARROW:
            PanelTextEntry_Move(0, -1);
            return 0;
        case KEY_DOWNARROW:
            PanelTextEntry_Move(0, 1);
            return 0;
        case PANEL_TEXT_SELECT_KEY:
            return panel_text_keys[panel_text_selection];
        case KEY_ENTER:
            while (*text == ' ')
                ++text;
            return *text ? KEY_ENTER : 0;
        default:
            return key;
    }
}

static void PanelTextEntry_DrawCentered(const doom_char_t* text, int x, int y)
{
    int columns = V_TextColumns(text, D_TextUnits(text));
    doom_textbox_t box = {text, x - columns * DOOM_TEXT_CELL_WIDTH / 2,
                          TEXT_Y(y), columns, 1};
    doom_push_textbox(&box);
}

static void PanelTextEntry_Draw(const doom_char_t* text, const doom_char_t* title)
{
    int picture_width = DOOM_FRAMEBUFFER_WIDTH - DOOM_LETTERBOX_LEFT - DOOM_LETTERBOX_RIGHT;
    int center = DOOM_LETTERBOX_LEFT + picture_width / 2;
    int pitch = picture_width / (PANEL_TEXT_COLUMNS + 1);
    int first_key = center - pitch * (PANEL_TEXT_COLUMNS - 1) / 2;
    doom_char_t key_label[12];
    doom_char_t name[DOOM_FRAMEBUFFER_WIDTH / DOOM_TEXT_CELL_WIDTH + 1];

    PanelTextEntry_DrawCentered(title, center, 18);
    D_CopyText(name, DOOM_TEXT_CAPACITY(name), text);
    D_AppendText(name, DOOM_TEXT_CAPACITY(name), DOOM_TEXT("_"));
    PanelTextEntry_DrawCentered(name, center, 42);

    for (int i = 0; i < PANEL_TEXT_KEY_COUNT; ++i)
    {
        doom_char_t ascii_label[] = {panel_text_keys[i], 0};
        const doom_char_t* label = ascii_label;
        if (panel_text_keys[i] == ' ')
            label = D_Text(TXT_TEXTENTRY_SPACE);

        if (i == panel_text_selection)
        {
            D_CopyText(key_label, DOOM_TEXT_CAPACITY(key_label), DOOM_TEXT("["));
            D_AppendText(key_label, DOOM_TEXT_CAPACITY(key_label), label);
            D_AppendText(key_label, DOOM_TEXT_CAPACITY(key_label), DOOM_TEXT("]"));
            label = key_label;
        }
        PanelTextEntry_DrawCentered(label, first_key + i % PANEL_TEXT_COLUMNS * pitch,
                                    72 + i / PANEL_TEXT_COLUMNS * 21);
    }

    PanelTextEntry_DrawCentered(D_Text(TXT_TEXTENTRY_MOVE), center, 163);
    PanelTextEntry_DrawCentered(D_Text(TXT_TEXTENTRY_ACTIONS), center, 178);
}
