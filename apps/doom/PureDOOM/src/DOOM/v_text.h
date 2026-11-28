#ifndef V_TEXT_H
#define V_TEXT_H

#include "DOOM.h"

#define DOOM_TEXT_CAPACITY(array) (sizeof(array) / sizeof((array)[0]))

static inline int D_TextUnits(const doom_char_t* text)
{
    int length = 0;
    while (text[length])
        ++length;
    return length;
}

static inline void D_CopyText(doom_char_t* dest, int capacity, const doom_char_t* src)
{
    int i = 0;
    while (i + 1 < capacity && src[i])
    {
        dest[i] = src[i];
        ++i;
    }
    dest[i] = 0;
}

static inline void D_AppendText(doom_char_t* dest, int capacity, const doom_char_t* src)
{
    int used = D_TextUnits(dest);
    D_CopyText(dest + used, capacity - used, src);
}

static inline void D_CopyAscii(doom_char_t* dest, int capacity, const char* src)
{
    int i = 0;
    while (i + 1 < capacity && src[i])
    {
        dest[i] = (unsigned char)src[i];
        ++i;
    }
    dest[i] = 0;
}

static inline void D_AppendAscii(doom_char_t* dest, int capacity, const char* src)
{
    int used = D_TextUnits(dest);
    D_CopyAscii(dest + used, capacity - used, src);
}

#ifdef DOOM_USE_VGA_SIZE
#define TEXT_COLUMNS (DOOM_FRAMEBUFFER_WIDTH / DOOM_TEXT_CELL_WIDTH)
#define TEXT_ROWS (DOOM_FRAMEBUFFER_HEIGHT / DOOM_TEXT_CELL_HEIGHT)
#define TEXT_X(x) (DOOM_LETTERBOX_LEFT + (x) * DOOM_FRAMEBUFFER_WIDTH / DOOM_RENDER_WIDTH)
#define TEXT_Y(y) (DOOM_LETTERBOX_TOP + (y) * DOOM_PICTURE_HEIGHT / DOOM_RENDER_HEIGHT)

void V_ClearTextBoxes(void);
void V_DrawTextBoxes(unsigned char* framebuffer, int channels, const unsigned char* palette);
void V_PushTextRange(const doom_textbox_t* box, int units);
int V_TextColumns(const doom_char_t* text, int units);
int V_TextPrefixUnits(const doom_char_t* text, int characters);
int V_TextLength(const doom_char_t* text);
#endif

#endif
