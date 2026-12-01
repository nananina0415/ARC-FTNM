#ifndef ROGUE_GLYPH_BITMAP_H
#define ROGUE_GLYPH_BITMAP_H

#include <stdint.h>

enum { GLYPH_SIZE = 16 };

void raster_glyph(uint32_t *pixels, int stride, uint16_t glyph, int width, int invert);

#endif
