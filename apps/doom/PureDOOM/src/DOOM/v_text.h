#ifndef V_TEXT_H
#define V_TEXT_H

#include "DOOM.h"

#ifdef DOOM_USE_VGA_SIZE
#define TEXT_COLUMNS (DOOM_FRAMEBUFFER_WIDTH / DOOM_TEXT_CELL_WIDTH)
#define TEXT_ROWS (DOOM_FRAMEBUFFER_HEIGHT / DOOM_TEXT_CELL_HEIGHT)
#define TEXT_X(x) (DOOM_LETTERBOX_LEFT + (x) * DOOM_FRAMEBUFFER_WIDTH / DOOM_RENDER_WIDTH)
#define TEXT_Y(y) (DOOM_LETTERBOX_TOP + (y) * DOOM_PICTURE_HEIGHT / DOOM_RENDER_HEIGHT)

void V_ClearTextBoxes(void);
void V_DrawTextBoxes(unsigned char* framebuffer, int channels, const unsigned char* palette);
void V_PushTextRange(const doom_textbox_t* box, int bytes);
int V_TextColumns(const char* text, int bytes);
int V_TextPrefixBytes(const char* text, int characters);
int V_TextLength(const char* text);
#endif

#endif
