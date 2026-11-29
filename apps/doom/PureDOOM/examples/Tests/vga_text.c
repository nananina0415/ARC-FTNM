#if defined(DOOM_EXAMPLE_USE_SINGLE_HEADER)
#define DOOM_IMPLEMENTATION
#include "PureDOOM.h"
#else
#include "DOOM/DOOM.h"
#include "DOOM/doomdef.h"
#include "DOOM/doomstat.h"
#include "DOOM/dstrings.h"
#include "DOOM/hu_stuff.h"
#include "DOOM/f_finale.h"
#include "DOOM/v_video.h"
#include "DOOM/v_text.h"
extern int finalecount, finalestage;
extern char* finaleflat;
extern const doom_char_t* finaletext;
void F_TextWrite(void);
void M_StartMessage(const doom_char_t*, void*, doom_boolean);
void M_Drawer(void);
void M_ReadSaveStrings(void);
void M_DrawLoad(void);
void M_DoSave(int slot);
extern char savedescription[];
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void snapshot(const char* filename)
{
    memset(screens[0], 0, SCREENWIDTH * SCREENHEIGHT);
    const unsigned char* pixels = doom_get_framebuffer(1);
    FILE* out = fopen(filename, "wb");
    if (!out || fwrite(pixels, 1, DOOM_FRAMEBUFFER_WIDTH * DOOM_FRAMEBUFFER_HEIGHT, out)
                != DOOM_FRAMEBUFFER_WIDTH * DOOM_FRAMEBUFFER_HEIGHT || fclose(out))
        exit(EXIT_FAILURE);
    V_ClearTextBoxes();
}

int main(int argc, char** argv)
{
    doom_init(argc, argv, 0);
    gameepisode = gamemap = 1;
    HU_Start();
    players[consoleplayer].message = D_Text(TXT_GOTARMOR);
    HU_Ticker();
    HU_Drawer();
    snapshot("hud.raw");

    netgame = true;
    playeringame[1] = true;
    const char incoming[] = {1, 'A', 'B', KEY_ENTER};
    for (unsigned i = 0; i < sizeof(incoming); ++i)
    {
        players[1].cmd.chatchar = incoming[i];
        HU_Ticker();
    }
    HU_Drawer();
    snapshot("chat.raw");
    netgame = false;

    M_ReadSaveStrings();
    M_DrawLoad();
    snapshot("saves.raw");
    M_DoSave(0);
    if (strcmp(savedescription, "ASCII SAVE") != 0)
        return EXIT_FAILURE;

    M_StartMessage(D_Text(TXT_LOADNET), 0, false);
    M_Drawer();
    snapshot("menu.raw");

    finaleflat = "FLOOR4_8";
    finaletext = D_Text(TXT_E1TEXT);
    finalecount = 100;
    F_TextWrite();
    snapshot("ending.raw");

    doom_char_t mixed[] = {'A', 0xd55c, 'B', 0};
    doom_textbox_t box = {mixed, 0, 0, 4, 1};
    doom_push_textbox(&box);
    mixed[0] = 'X';
    snapshot("mixed.raw");
    mixed[0] = 'A';
    box.boxwidth = 2;
    box.boxheight = 2;
    doom_push_textbox(&box);
    snapshot("wrapped.raw");
    box.boxheight = 1;
    doom_push_textbox(&box);
    snapshot("clipped.raw");

    const doom_char_t skipped[] = {'A', 0xd83d, 0xde00, 'B', 0};
    box.text = skipped;
    doom_push_textbox(&box);
    snapshot("surrogate.raw");
    finaletext = skipped;
    finalecount = 16;
    F_TextWrite();
    snapshot("reveal.raw");
    finalecount = 255;
    F_Ticker();
    if (finalestage != 0)
        return EXIT_FAILURE;
    F_Ticker();
    return finalestage == 1 ? EXIT_SUCCESS : EXIT_FAILURE;
}
