#ifndef V_FONT_H
#define V_FONT_H

#include "DOOM.h"

#ifdef DOOM_USE_VGA_SIZE
typedef struct
{
    unsigned short first, last, index, cells;
} font_range_t;

extern const font_range_t v_font_ranges[];
extern const int v_font_range_count;
extern const char v_half_glyphs[][17];
extern const char v_full_glyphs[][33];
#endif

#endif
