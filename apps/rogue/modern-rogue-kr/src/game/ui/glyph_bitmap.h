#ifndef ROGUE_GLYPH_BITMAP_H
#define ROGUE_GLYPH_BITMAP_H

#include <stdint.h>

enum { GLYPH_SIZE = 16, ASCII_GLYPH_WIDTH = GLYPH_SIZE / 2 };

uint16_t decode_utf8(const char **text);
int text_glyph_columns(uint16_t glyph);
int decode_text_line(uint16_t *line, const char *text, int column_limit);
void raster_glyph(uint32_t *pixels, int stride, uint16_t glyph, int width, int invert);

#endif
