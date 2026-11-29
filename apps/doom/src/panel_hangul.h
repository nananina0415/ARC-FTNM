typedef struct
{
    doom_char_t initial;
    doom_char_t vowel;
    doom_char_t final;
} panel_hangul_t;

typedef struct
{
    panel_hangul_t composing;
    doom_char_t committed;
} panel_hangul_step_t;

static const doom_char_t hangul_initials[] = DOOM_TEXT("ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ");
static const doom_char_t hangul_vowels[] = DOOM_TEXT("ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ");
static const doom_char_t hangul_finals[] = DOOM_TEXT(" ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ");

static const doom_char_t hangul_vowel_pairs[] = DOOM_TEXT("ㅗㅏㅘㅗㅐㅙㅗㅣㅚㅜㅓㅝㅜㅔㅞㅜㅣㅟㅡㅣㅢ");
static const doom_char_t hangul_final_pairs[] = DOOM_TEXT("ㄱㅅㄳㄴㅈㄵㄴㅎㄶㄹㄱㄺㄹㅁㄻㄹㅂㄼㄹㅅㄽㄹㅌㄾㄹㅍㄿㄹㅎㅀㅂㅅㅄ");

static int PanelHangul_Index(const doom_char_t* alphabet, doom_char_t letter)
{
    for (int i = 0; alphabet[i]; ++i)
        if (alphabet[i] == letter)
            return i;
    return -1;
}

static doom_char_t PanelHangul_Glyph(panel_hangul_t state)
{
    if (!state.initial)
        return state.vowel;
    if (!state.vowel)
        return state.initial;

    int initial = PanelHangul_Index(hangul_initials, state.initial);
    int vowel = PanelHangul_Index(hangul_vowels, state.vowel);
    int final = state.final ? PanelHangul_Index(hangul_finals, state.final) : 0;
    return 0xac00 + (initial * 21 + vowel) * 28 + final;
}

static doom_char_t PanelHangul_Combine(const doom_char_t* pairs, doom_char_t first, doom_char_t second)
{
    for (; *pairs; pairs += 3)
        if (pairs[0] == first && pairs[1] == second)
            return pairs[2];
    return 0;
}

static const doom_char_t* PanelHangul_Parts(const doom_char_t* pairs, doom_char_t combined)
{
    for (; *pairs; pairs += 3)
        if (pairs[2] == combined)
            return pairs;
    return 0;
}

static panel_hangul_step_t PanelHangul_Type(panel_hangul_t state, doom_char_t letter)
{
    if (PanelHangul_Index(hangul_vowels, letter) >= 0)
    {
        if (!state.vowel)
        {
            state.vowel = letter;
            return (panel_hangul_step_t){state, 0};
        }
        if (state.final)
        {
            // 받침 뒤의 모음은 받침의 마지막 자음을 다음 글자의 초성으로 옮긴다.
            const doom_char_t* parts = PanelHangul_Parts(hangul_final_pairs, state.final);
            doom_char_t initial = parts ? parts[1] : state.final;
            state.final = parts ? parts[0] : 0;
            return (panel_hangul_step_t){{initial, letter, 0}, PanelHangul_Glyph(state)};
        }

        doom_char_t combined = PanelHangul_Combine(hangul_vowel_pairs, state.vowel, letter);
        if (!combined)
            return (panel_hangul_step_t){{0, letter, 0}, PanelHangul_Glyph(state)};
        state.vowel = combined;
        return (panel_hangul_step_t){state, 0};
    }

    if (state.initial && state.vowel)
    {
        if (!state.final && PanelHangul_Index(hangul_finals, letter) > 0)
        {
            state.final = letter;
            return (panel_hangul_step_t){state, 0};
        }

        doom_char_t combined = PanelHangul_Combine(hangul_final_pairs, state.final, letter);
        if (combined)
        {
            state.final = combined;
            return (panel_hangul_step_t){state, 0};
        }
    }

    return (panel_hangul_step_t){{letter, 0, 0}, PanelHangul_Glyph(state)};
}

static panel_hangul_t PanelHangul_Backspace(panel_hangul_t state)
{
    if (state.final)
    {
        const doom_char_t* parts = PanelHangul_Parts(hangul_final_pairs, state.final);
        state.final = parts ? parts[0] : 0;
    }
    else if (state.vowel)
    {
        const doom_char_t* parts = PanelHangul_Parts(hangul_vowel_pairs, state.vowel);
        state.vowel = parts ? parts[0] : 0;
    }
    else
        state.initial = 0;
    return state;
}
