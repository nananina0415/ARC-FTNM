#include <string.h>
#include "glyph_bitmap.h"

struct bitmap {
    uint32_t code;
    uint16_t rows[GLYPH_SIZE];
};
#include "rogue_font.inc"

enum { TEXT_FIRST = ' ', TEXT_LAST = '~', HANGUL_FIRST = 0xac00, HANGUL_LAST = 0xd7a3 };

static const struct bitmap *lookup(uint32_t code)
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

unsigned int text_width(const char *text)
{
    unsigned int columns = 0;
    while (*text)
        columns += text_glyph_columns(decode_utf8(&text));
    return columns;
}

bool text_is_blank(const char *text)
{
    while (*text) {
        uint16_t glyph = decode_utf8(&text);
        if (glyph != ' ' && !(glyph >= '\t' && glyph <= '\r') &&
            glyph != 0x0085 && glyph != 0x00a0 && glyph != 0x1680 &&
            !(glyph >= 0x2000 && glyph <= 0x200a) &&
            glyph != 0x2028 && glyph != 0x2029 && glyph != 0x202f &&
            glyph != 0x205f && glyph != 0x3000)
            return false;
    }
    return true;
}

void copy_text_columns(char *target, size_t capacity, const char *text, unsigned int columns)
{
    if (!capacity)
        return;
    const char *end = text;
    while (*end) {
        const char *next = end;
        unsigned int width = (unsigned int)text_glyph_columns(decode_utf8(&next));
        if (width > columns || (size_t)(next - text) >= capacity)
            break;
        columns -= width;
        end = next;
    }
    size_t bytes = (size_t)(end - text);
    memcpy(target, text, bytes);
    target[bytes] = '\0';
}

static unsigned int utf8_bytes(int glyph)
{
    return glyph < 0x80 ? 1 : glyph < 0x800 ? 2 : 3;
}

void append_text_character(char *target, size_t capacity, unsigned int column_limit, int glyph)
{
    if (glyph < ' ' || glyph > UINT16_MAX || (glyph >= 0x7f && glyph < 0xa0) ||
        (glyph >= 0xd800 && glyph <= 0xdfff) ||
        text_width(target) + text_glyph_columns((uint16_t)glyph) > column_limit)
        return;
    size_t length = strlen(target);
    unsigned int bytes = utf8_bytes(glyph);
    if (length + bytes >= capacity)
        return;
    unsigned char *output = (unsigned char *)target + length;
    if (bytes == 1)
        *output++ = (unsigned char)glyph;
    else {
        if (bytes == 3)
            *output++ = (unsigned char)(0xe0 | (glyph >> 12));
        *output++ = (unsigned char)((bytes == 2 ? 0xc0 : 0x80) | ((glyph >> 6) & (bytes == 2 ? 0x1f : 0x3f)));
        *output++ = (unsigned char)(0x80 | (glyph & 0x3f));
    }
    *output = 0;
}

void remove_text_character(char *text)
{
    size_t length = strlen(text);
    if (length) {
        do {
            --length;
        } while (length && ((unsigned char)text[length] & 0xc0) == 0x80);
        text[length] = '\0';
    }
}

size_t encode_codepoint_utf8(uint32_t codepoint, char bytes[4])
{
    if (codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff))
        codepoint = 0xfffd;
    if (codepoint < 0x80) {
        bytes[0] = (char)codepoint;
        return 1;
    }
    size_t size = codepoint < 0x800 ? 2 : codepoint < 0x10000 ? 3 : 4;
    const unsigned char prefix[] = {0, 0, 0xc0, 0xe0, 0xf0};
    for (size_t index = size; index > 1; --index) {
        bytes[index - 1] = (char)(0x80 | (codepoint & 0x3f));
        codepoint >>= 6;
    }
    bytes[0] = (char)(prefix[size] | codepoint);
    return size;
}

static void raster_pattern(uint32_t *pixels, int stride, const uint16_t *rows,
                           int width, int invert, uint32_t color)
{
    for (int row = 0; row < GLYPH_SIZE; ++row) {
        unsigned bits = rows[row];
        if (invert) bits = ~bits;
        for (int col = 0; col < width; ++col)
            pixels[row * stride + col] = bits & (1u << (width - col - 1)) ? color : 0;
    }
}

void raster_tile(uint32_t *pixels, int stride, const dungeon_visual *visual, int invert, uint32_t color)
{
    const uint16_t *rows = visual->bitmap ? visual->bitmap : lookup(visual->codepoint)->rows;
    uint16_t combined[GLYPH_SIZE];
    if (visual->suffix) {
        enum { SUFFIX_WIDTH = 5 };
        const uint16_t *suffix = lookup(visual->suffix)->rows;
        memcpy(combined, rows, sizeof combined);
        int y = 0;
        for (int source_y = 0; source_y < GLYPH_SIZE; ++source_y) {
            /* §의 위아래 둥근 획을 유지하는 두 행만 건너뛴다. */
            if (source_y == 4 || source_y == 11)
                continue;
            for (int x = 0; x < SUFFIX_WIDTH; ++x) {
                int source_x = (2 * x + 1) * GLYPH_SIZE / (2 * SUFFIX_WIDTH);
                if (suffix[source_y] & (1u << (GLYPH_SIZE - 1 - source_x)))
                    combined[y] |= 1u << (SUFFIX_WIDTH - 1 - x);
            }
            ++y;
        }
        rows = combined;
    }
    raster_pattern(pixels, stride, rows, GLYPH_SIZE, color ? 0 : invert, color ? color : 0xffffff);
    int dx = visual->facing_x, dy = visual->facing_y;
    if (dx || dy) {
        int half = GLYPH_SIZE / 2;
        int quarter = GLYPH_SIZE / 4;
        int x = dx > 0 ? quarter : dx < 0 ? GLYPH_SIZE - 1 - quarter : half;
        int y = dy > 0 ? quarter : dy < 0 ? GLYPH_SIZE - 1 - quarter : half;
        if (!dy)
            x -= 2 * dx;
        if (!dx && dy < 0)
            ++y;
        uint32_t marker = color ? 0xffdd55 : 0xffffff;
        pixels[y * stride + x] ^= marker;
        for (int i = 1; i <= 2; ++i) {
            int back_x = x - dx * i, back_y = y - dy * i;
            pixels[(back_y + dx * i) * stride + back_x - dy * i] ^= marker;
            pixels[(back_y - dx * i) * stride + back_x + dy * i] ^= marker;
        }
    }
}

void raster_colored_glyph(uint32_t *pixels, int stride, uint16_t glyph, int width, int invert, uint32_t color)
{
    int text_code = glyph >= TEXT_FIRST && glyph <= TEXT_LAST ? glyph : '?';
    const uint16_t *rows;
    if (width != GLYPH_SIZE)
        rows = text_font[text_code - TEXT_FIRST];
    else if (glyph >= HANGUL_FIRST && glyph <= HANGUL_LAST)
        rows = hangul_font[glyph - HANGUL_FIRST];
    else
        rows = lookup(glyph)->rows;
    raster_pattern(pixels, stride, rows, width, invert, color ? color : 0xffffff);
}

void raster_glyph(uint32_t *pixels, int stride, uint16_t glyph, int width, int invert)
{
    raster_colored_glyph(pixels, stride, glyph, width, invert, 0);
}
