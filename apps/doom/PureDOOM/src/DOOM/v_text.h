#ifndef V_TEXT_H
#define V_TEXT_H

#include "DOOM.h"

#define DOOM_TEXT_CAPACITY(array) (sizeof(array) / sizeof((array)[0]))

static inline int D_IsWideTextKey(int key)
{
#ifdef DOOM_USE_VGA_SIZE
    return key >= 0x100 && key <= 0xfffd && (key < 0xd800 || key > 0xdfff);
#else
    (void)key;
    return 0;
#endif
}

static inline void D_ReadTextLE(doom_char_t* dest, int capacity, const unsigned char* src)
{
    int i = 0;
    while (i + 1 < capacity)
    {
        unsigned int unit = src[2 * i] | (src[2 * i + 1] << 8);
        if (!unit)
            break;
#ifdef DOOM_USE_VGA_SIZE
        dest[i++] = (doom_char_t)unit;
#else
        dest[i++] = unit < 0x80 ? (doom_char_t)unit : '?';
#endif
    }
    dest[i] = 0;
}

static inline void D_WriteTextLE(unsigned char* dest, int capacity, const doom_char_t* src)
{
    int i = 0;
    for (; i + 1 < capacity && src[i]; ++i)
    {
#ifdef DOOM_USE_VGA_SIZE
        unsigned int unit = src[i];
#else
        unsigned int unit = (unsigned char)src[i];
#endif
        dest[2 * i] = (unsigned char)unit;
        dest[2 * i + 1] = (unsigned char)(unit >> 8);
    }
    for (; i < capacity; ++i)
    {
        dest[2 * i] = 0;
        dest[2 * i + 1] = 0;
    }
}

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
// mask가 0이 아니면 그린 화소의 비트를 켠다: 줄 y가 y × mask_stride부터, 바이트 b의 비트 i가 화소 8b+i
void V_DrawTextBoxes(unsigned char* framebuffer, int channels, const unsigned char* palette,
                     unsigned char* mask, int mask_stride);
void V_PushTextRange(const doom_textbox_t* box, int units);
int V_TextColumns(const doom_char_t* text, int units);
int V_TextPrefixUnits(const doom_char_t* text, int characters);
int V_TextLength(const doom_char_t* text);
#endif

#endif
