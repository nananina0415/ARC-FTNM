#ifndef ROGUE_GLYPH_BITMAP_H
#define ROGUE_GLYPH_BITMAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "dungeon_tiles.h"

enum { GLYPH_SIZE = 16, ASCII_GLYPH_WIDTH = GLYPH_SIZE / 2 };

unsigned int text_width(const char *text);
bool text_is_blank(const char *text);
void copy_text_columns(char *target, size_t capacity, const char *text, unsigned int columns);
void append_text_character(char *target, size_t capacity, unsigned int column_limit, int glyph);
void remove_text_character(char *text);
uint16_t decode_utf8(const char **text);
int text_glyph_columns(uint16_t glyph);
int decode_text_line(uint16_t *line, const char *text, int column_limit);
size_t encode_codepoint_utf8(uint32_t codepoint, char bytes[4]);
void raster_tile(uint32_t *pixels, int stride, const dungeon_visual *visual, int invert, uint32_t color);
void raster_colored_glyph(uint32_t *pixels, int stride, uint16_t glyph, int width, int invert, uint32_t color);
void raster_glyph(uint32_t *pixels, int stride, uint16_t glyph, int width, int invert);

#endif
