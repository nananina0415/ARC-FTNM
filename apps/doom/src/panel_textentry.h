typedef struct
{
    const char* language_id;
    const doom_char_t* keys;
    doom_boolean compose_hangul;
} panel_keyboard_t;

// 영어 자판은 빌드에 포함된 표시 언어와 별개로 항상 사용할 수 있다.
static const panel_keyboard_t panel_keyboards[] = {
    {"english", DOOM_TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_"), false},
    {"korean", DOOM_TEXT("ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎㅏㅐㅑㅒㅓㅔㅕㅖㅗㅛㅜㅠㅡㅣ0123456789 -_"), true}
};

enum
{
    PANEL_TEXT_COLUMNS = 10,
    PANEL_TEXT_SELECT_KEY = 0x80
};

static int panel_text_selection;
static panel_hangul_t panel_hangul;
static doom_boolean panel_use_english;

static const panel_keyboard_t* PanelTextEntry_Layout(void)
{
    const char* language_id = D_LanguageId();
    for (unsigned i = 1; i < DOOM_TEXT_CAPACITY(panel_keyboards); ++i)
        if (doom_strcmp(language_id, panel_keyboards[i].language_id) == 0)
            return &panel_keyboards[i];

    return &panel_keyboards[0];
}

static void PanelTextEntry_Begin(void)
{
    panel_text_selection = 0;
    panel_hangul = (panel_hangul_t){0};
    panel_use_english = false;
}

static const doom_char_t* PanelTextEntry_Keys(const panel_keyboard_t* layout)
{
    return layout->compose_hangul && panel_use_english ? panel_keyboards[0].keys : layout->keys;
}

static void PanelTextEntry_Move(int count, int horizontal, int vertical)
{
    int rows = (count + PANEL_TEXT_COLUMNS - 1) / PANEL_TEXT_COLUMNS;
    int row = (panel_text_selection / PANEL_TEXT_COLUMNS + vertical + rows) % rows;
    int first = row * PANEL_TEXT_COLUMNS;
    int columns = count - first;
    if (columns > PANEL_TEXT_COLUMNS)
        columns = PANEL_TEXT_COLUMNS;
    int column = panel_text_selection % PANEL_TEXT_COLUMNS;
    if (column >= columns)
        column = columns - 1;
    panel_text_selection = first + (column + horizontal + columns) % columns;
}

static void PanelTextEntry_EditHangul(panel_hangul_step_t step, const doom_char_t* text,
                                     int capacity, doom_boolean (*set_name)(const doom_char_t*))
{
    doom_char_t candidate[SAVESTRINGSIZE];
    int length = D_TextUnits(text);
    if (panel_hangul.initial || panel_hangul.vowel)
        --length;
    doom_char_t glyph = PanelHangul_Glyph(step.composing);
    if (length + (step.committed != 0) + (glyph != 0) >= capacity)
        return;

    D_CopyText(candidate, length + 1, text);
    if (step.committed)
        candidate[length++] = step.committed;
    if (glyph)
        candidate[length++] = glyph;
    candidate[length] = 0;
    if (set_name(candidate))
        panel_hangul = step.composing;
}

static int PanelTextEntry_Key(int key, const doom_char_t* text, int capacity,
                              doom_boolean (*set_name)(const doom_char_t*))
{
    const panel_keyboard_t* layout = PanelTextEntry_Layout();
    const doom_char_t* keys = PanelTextEntry_Keys(layout);
    int key_count = D_TextUnits(keys);
    int count = key_count + layout->compose_hangul;
    if (panel_text_selection >= count)
        panel_text_selection = 0;

    switch (key)
    {
        case KEY_LEFTARROW:
            PanelTextEntry_Move(count, -1, 0);
            return 0;
        case KEY_RIGHTARROW:
            PanelTextEntry_Move(count, 1, 0);
            return 0;
        case KEY_UPARROW:
            PanelTextEntry_Move(count, 0, -1);
            return 0;
        case KEY_DOWNARROW:
            PanelTextEntry_Move(count, 0, 1);
            return 0;
        case PANEL_TEXT_SELECT_KEY:
        {
            if (panel_text_selection == key_count)
            {
                panel_use_english = !panel_use_english;
                panel_text_selection = 0;
                panel_hangul = (panel_hangul_t){0};
                return 0;
            }

            doom_char_t letter = keys[panel_text_selection];
            if (layout->compose_hangul && D_IsWideTextKey(letter))
            {
                PanelTextEntry_EditHangul(PanelHangul_Type(panel_hangul, letter), text, capacity, set_name);
                return 0;
            }
            panel_hangul = (panel_hangul_t){0};
            return letter;
        }
        case KEY_BACKSPACE:
            if (panel_hangul.initial || panel_hangul.vowel)
            {
                panel_hangul_step_t step = {PanelHangul_Backspace(panel_hangul), 0};
                PanelTextEntry_EditHangul(step, text, capacity, set_name);
                return 0;
            }
            return key;
        case KEY_ENTER:
            panel_hangul = (panel_hangul_t){0};
            while (*text == ' ')
                ++text;
            return *text ? KEY_ENTER : 0;
        default:
            panel_hangul = (panel_hangul_t){0};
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
    const panel_keyboard_t* layout = PanelTextEntry_Layout();
    const doom_char_t* keys = PanelTextEntry_Keys(layout);
    int key_count = D_TextUnits(keys);
    int count = key_count + layout->compose_hangul;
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

    for (int i = 0; i < count; ++i)
    {
        doom_char_t character_label[] = {keys[i], 0};
        const doom_char_t* label = character_label;
        if (i == key_count)
            label = panel_use_english ? DOOM_TEXT("한글") : DOOM_TEXT("ABC");
        else if (keys[i] == ' ')
            label = D_Text(TXT_TEXTENTRY_SPACE);

        if (i == panel_text_selection)
        {
            D_CopyText(key_label, DOOM_TEXT_CAPACITY(key_label), DOOM_TEXT("["));
            D_AppendText(key_label, DOOM_TEXT_CAPACITY(key_label), label);
            D_AppendText(key_label, DOOM_TEXT_CAPACITY(key_label), DOOM_TEXT("]"));
            label = key_label;
        }
        PanelTextEntry_DrawCentered(label, first_key + i % PANEL_TEXT_COLUMNS * pitch,
                                    68 + i / PANEL_TEXT_COLUMNS * 20);
    }

    PanelTextEntry_DrawCentered(D_Text(TXT_TEXTENTRY_MOVE), center, 163);
    PanelTextEntry_DrawCentered(D_Text(TXT_TEXTENTRY_ACTIONS), center, 178);
}
