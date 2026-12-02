#ifndef ROGUE_GLYPH_BITMAP_H
#define ROGUE_GLYPH_BITMAP_H

#include <stddef.h>
#include <stdint.h>

enum { GLYPH_SIZE = 16, ASCII_GLYPH_WIDTH = GLYPH_SIZE / 2 };

enum { LEFT_HALF_BLOCK = 0x258c, RIGHT_HALF_BLOCK = 0x2590 };

unsigned int text_width(const char *text);
void append_text_character(char *target, size_t capacity, unsigned int column_limit, int glyph);
void remove_text_character(char *text);
uint16_t decode_utf8(const char **text);
int text_glyph_columns(uint16_t glyph);
int decode_text_line(uint16_t *line, const char *text, int column_limit);
void raster_glyph(uint32_t *pixels, int stride, uint16_t glyph, int width, int invert);

#endif
