#include <stddef.h>
#include "glyph_bitmap.h"

struct bitmap {
    uint16_t code;
    uint16_t rows[GLYPH_SIZE];
};
#include "rogue_font.inc"

enum { TEXT_FIRST = ' ', TEXT_LAST = '~' };

static const struct bitmap *lookup(uint16_t code)
{
    size_t lo = 0, hi = sizeof font / sizeof *font;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (font[mid].code == code) return &font[mid];
        if (font[mid].code < code) lo = mid + 1;
        else hi = mid;
    }
    return &font['?' - TEXT_FIRST];
}

void raster_glyph(uint32_t *pixels, int stride, uint16_t glyph, int width, int invert)
{
    int text_code = glyph >= TEXT_FIRST && glyph <= TEXT_LAST ? glyph : '?';
    const uint16_t *rows = width == GLYPH_SIZE ? lookup(glyph)->rows : text_font[text_code - TEXT_FIRST];
    for (int row = 0; row < GLYPH_SIZE; ++row) {
        unsigned bits = rows[row];
        if (invert) bits = ~bits;
        for (int col = 0; col < width; ++col)
            pixels[row * stride + col] = bits & (1u << (width - col - 1)) ? 0xffffff : 0;
    }
}
