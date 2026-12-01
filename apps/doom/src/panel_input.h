#ifndef DOOM_PANEL_INPUT_H
#define DOOM_PANEL_INPUT_H

#include <stdint.h>

enum
{
    PANEL_A = 1u << 0,
    PANEL_B = 1u << 1,
    PANEL_C = 1u << 2,
    PANEL_D = 1u << 3,
    PANEL_W = 1u << 4,
    PANEL_X = 1u << 5,
    PANEL_Y = 1u << 6,
    PANEL_Z = 1u << 7,
    PANEL_M = 1u << 8,
    PANEL_P = 1u << 9,
    PANEL_STICK_LEFT = 1u << 16,
    PANEL_STICK_RIGHT = 1u << 17,
    PANEL_STICK_UP = 1u << 18,
    PANEL_STICK_DOWN = 1u << 19
};

static unsigned char panel_keys[256];

static void Panel_SetKey(unsigned char* source, const unsigned char* other,
                         int key, int down)
{
    if ((unsigned)key >= 256 || source[key] == down)
        return;

    source[key] = down;
    if (other && other[key])
        return;
    if (down)
        doom_key_down((doom_key_t)key);
    else
        doom_key_up((doom_key_t)key);
}

static void Panel_WantKey(unsigned char* wanted, uint32_t input, uint32_t mask, int key)
{
    if ((input & mask) && key > 0 && key < 256)
        wanted[key] = 1;
}

static void Panel_Update(uint32_t input, const unsigned char* keyboard)
{
    enum { GAME, MAP, MENU, PROMPT, BOARD, NAME_ENTRY };
    static int previous_mode = GAME;
    static uint32_t previous_input, ignored;
    int mode = (SB_EnteringName() || saveStringEnter) ? NAME_ENTRY :
               messageToPrint ? PROMPT :
               menuactive ? MENU : D_ShowingScoreboard() ? BOARD :
               automapactive ? MAP : GAME;

    // 화면이 바뀌면 이미 눌린 입력은 뗄 때까지 새 화면에서 처리하지 않는다.
    if (previous_mode != mode)
    {
#ifdef DOOM_USE_VGA_SIZE
        if (mode == NAME_ENTRY && SB_EnteringName())
            PanelTextEntry_Begin();
#endif
        ignored |= previous_input;
        previous_mode = mode;
    }
    previous_input = input;
    ignored &= input;
    input &= ~ignored;

    unsigned char wanted[256] = {0};
    if (mode != NAME_ENTRY && mode != BOARD &&
        (mode != MENU || MainDef.menuitems != TitleMenu))
        Panel_WantKey(wanted, input, PANEL_P, DOOM_KEY_ESCAPE);
    if (mode == PROMPT)
    {
        Panel_WantKey(wanted, input, PANEL_A, DOOM_KEY_Y);
        Panel_WantKey(wanted, input, PANEL_B, DOOM_KEY_N);
    }
    else if (mode == GAME)
    {
        // 스틱 좌우가 좌우 이동이면 C/D는 회전이고, 회전이면 C/D는 좌우 이동이다(설정과 X로 바뀐다).
        int strafe = (doom_panel_stick_strafe != 0) ^ ((input & PANEL_X) != 0);
        Panel_WantKey(wanted, input, PANEL_STICK_UP, key_up);
        Panel_WantKey(wanted, input, PANEL_STICK_DOWN, key_down);
        Panel_WantKey(wanted, input, PANEL_STICK_LEFT, strafe ? key_strafeleft : key_left);
        Panel_WantKey(wanted, input, PANEL_STICK_RIGHT, strafe ? key_straferight : key_right);
        Panel_WantKey(wanted, input, PANEL_C, strafe ? key_left : key_strafeleft);
        Panel_WantKey(wanted, input, PANEL_D, strafe ? key_right : key_straferight);
        Panel_WantKey(wanted, input, PANEL_A, key_fire);
        Panel_WantKey(wanted, input, PANEL_B, key_speed);
        Panel_WantKey(wanted, input, PANEL_W, key_use);
        Panel_WantKey(wanted, input, PANEL_Y, key_prevweapon);
        Panel_WantKey(wanted, input, PANEL_Z, key_nextweapon);
        Panel_WantKey(wanted, input, PANEL_M, DOOM_KEY_TAB);
    }
    else
    {
        Panel_WantKey(wanted, input, PANEL_STICK_UP, DOOM_KEY_UP_ARROW);
        Panel_WantKey(wanted, input, PANEL_STICK_DOWN, DOOM_KEY_DOWN_ARROW);
        Panel_WantKey(wanted, input, PANEL_STICK_LEFT, DOOM_KEY_LEFT_ARROW);
        Panel_WantKey(wanted, input, PANEL_STICK_RIGHT, DOOM_KEY_RIGHT_ARROW);
        if (mode == MAP)
        {
            Panel_WantKey(wanted, input, PANEL_A, DOOM_KEY_EQUALS);
            Panel_WantKey(wanted, input, PANEL_B, DOOM_KEY_MINUS);
            Panel_WantKey(wanted, input, PANEL_C, DOOM_KEY_0);
            Panel_WantKey(wanted, input, PANEL_W, DOOM_KEY_G);
            Panel_WantKey(wanted, input, PANEL_X, DOOM_KEY_M);
            Panel_WantKey(wanted, input, PANEL_Y, DOOM_KEY_C);
            Panel_WantKey(wanted, input, PANEL_M, DOOM_KEY_TAB);
        }
        else if (mode == MENU)
        {
            Panel_WantKey(wanted, input, PANEL_A, DOOM_KEY_ENTER);
            Panel_WantKey(wanted, input, PANEL_B, DOOM_KEY_BACKSPACE);
            Panel_WantKey(wanted, input, PANEL_M, DOOM_KEY_M);
        }
        else if (mode == BOARD)
        {
            Panel_WantKey(wanted, input, PANEL_M | PANEL_A, DOOM_KEY_M);
        }
        else if (mode == NAME_ENTRY)
        {
#ifdef DOOM_USE_VGA_SIZE
            Panel_WantKey(wanted, input, PANEL_A, PANEL_TEXT_SELECT_KEY);
#endif
            Panel_WantKey(wanted, input, PANEL_B, DOOM_KEY_BACKSPACE);
            Panel_WantKey(wanted, input, PANEL_W, DOOM_KEY_ENTER);
            Panel_WantKey(wanted, input, PANEL_X, DOOM_KEY_ESCAPE);
        }
    }

    for (int key = 0; key < 256; ++key)
        if (!wanted[key])
            Panel_SetKey(panel_keys, keyboard, key, 0);
    for (int key = 0; key < 256; ++key)
        if (wanted[key])
            Panel_SetKey(panel_keys, keyboard, key, 1);
}

#endif
