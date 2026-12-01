#include <stddef.h>
#include "glyph_bitmap.h"

struct bitmap {
    uint16_t code;
    uint16_t rows[GLYPH_SIZE];
};
#include "rogue_font.inc"

enum { TEXT_FIRST = ' ', TEXT_LAST = '~', HANGUL_FIRST = 0xac00, HANGUL_LAST = 0xd7a3 };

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

uint16_t decode_utf8(const char **text)
{
    const unsigned char *bytes = (const unsigned char *)*text;
    unsigned first = *bytes++;
    unsigned value;
    unsigned remaining;
    if (first < 0x80) {
        *text = (const char *)bytes - (first == 0);
        return (uint16_t)first;
    }
    if (first >= 0xc2 && first < 0xe0) {
        value = first & 0x1f;
        remaining = 1;
    } else if (first >= 0xe0 && first < 0xf0) {
        value = first & 0x0f;
        remaining = 2;
    } else if (first >= 0xf0 && first <= 0xf4) {
        value = first & 0x07;
        remaining = 3;
    } else {
        *text = (const char *)bytes;
        return '?';
    }
    *text = (const char *)bytes;
    for (unsigned i = 0; i < remaining; ++i) {
        unsigned byte = *bytes;
        if ((byte & 0xc0) != 0x80) {
            *text = (const char *)bytes;
            return '?';
        }
        ++bytes;
        value = (value << 6) | (byte & 0x3f);
    }
    *text = (const char *)bytes;
    if ((remaining == 2 && value < 0x800) || remaining == 3 ||
        (value >= 0xd800 && value <= 0xdfff))
        return '?';
    return (uint16_t)value;
}

int text_glyph_columns(uint16_t glyph)
{
    return glyph < 0x80 ? 1 : 2;
}

int decode_text_line(uint16_t *line, const char *text, int column_limit)
{
    int columns = 0;
    while (*text) {
        uint16_t glyph = decode_utf8(&text);
        int width = text_glyph_columns(glyph);
        if (glyph == '\n' || columns + width > column_limit)
            break;
        *line++ = glyph;
        columns += width;
    }
    *line = 0;
    return columns;
}

void raster_glyph(uint32_t *pixels, int stride, uint16_t glyph, int width, int invert)
{
    int text_code = glyph >= TEXT_FIRST && glyph <= TEXT_LAST ? glyph : '?';
    const uint16_t *rows;
    if (width != GLYPH_SIZE)
        rows = text_font[text_code - TEXT_FIRST];
    else if (glyph >= HANGUL_FIRST && glyph <= HANGUL_LAST)
        rows = hangul_font[glyph - HANGUL_FIRST];
    else
        rows = lookup(glyph)->rows;
    for (int row = 0; row < GLYPH_SIZE; ++row) {
        unsigned bits = rows[row];
        if (invert) bits = ~bits;
        for (int col = 0; col < width; ++col)
            pixels[row * stride + col] = bits & (1u << (width - col - 1)) ? 0xffffff : 0;
    }
}
