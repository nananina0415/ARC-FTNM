#include "v_text.h"
#include "v_font.h"
#include "doom_config.h"
#include "i_system.h"

#ifdef DOOM_USE_VGA_SIZE
typedef struct queued_textbox_s
{
    doom_textbox_t box;
    doom_char_t* storage;
    int capacity;
    struct queued_textbox_s* next;
} queued_textbox_t;

static queued_textbox_t* first_textbox;
static queued_textbox_t* last_used_textbox;

void V_ClearTextBoxes(void)
{
    last_used_textbox = 0;
}

void V_PushTextRange(const doom_textbox_t* box, int units)
{
    if (!box || !box->text || units <= 0 || box->boxwidth <= 0 || box->boxheight <= 0)
        return;

    queued_textbox_t** slot = last_used_textbox ? &last_used_textbox->next : &first_textbox;
    if (!*slot)
    {
        *slot = (queued_textbox_t*)doom_malloc(sizeof(queued_textbox_t));
        if (!*slot)
        {
            I_Error("Out of memory for text boxes");
            return;
        }
        doom_memset(*slot, 0, sizeof(queued_textbox_t));
    }
    queued_textbox_t* entry = *slot;
    if (entry->capacity <= units)
    {
        if (units >= (int)(DOOM_MAXINT / sizeof(doom_char_t)))
        {
            I_Error("Text box string is too large");
            return;
        }
        int capacity = units + 1;
        if (entry->capacity <= (int)(DOOM_MAXINT / sizeof(doom_char_t)) / 2 && capacity < entry->capacity * 2)
            capacity = entry->capacity * 2;
        doom_char_t* storage = (doom_char_t*)doom_malloc(capacity * sizeof(doom_char_t));
        if (!storage)
        {
            I_Error("Out of memory for text");
            return;
        }
        if (entry->storage)
            doom_free(entry->storage);
        entry->storage = storage;
        entry->capacity = capacity;
    }
    doom_memcpy(entry->storage, box->text, units * sizeof(doom_char_t));
    entry->storage[units] = 0;
    entry->box = *box;
    entry->box.text = entry->storage;
    last_used_textbox = entry;
}

void doom_push_textbox(const doom_textbox_t* box)
{
    if (box && box->text)
        V_PushTextRange(box, D_TextUnits(box->text));
}

static const unsigned char* V_FontGlyph(unsigned int codepoint, int* cells)
{
    int low = 0;
    int high = v_font_range_count;
    while (low < high)
    {
        int middle = low + (high - low) / 2;
        const font_range_t* range = &v_font_ranges[middle];
        if (codepoint < range->first)
            high = middle;
        else if (codepoint > range->last)
            low = middle + 1;
        else
        {
            unsigned int index = range->index + codepoint - range->first;
            *cells = range->cells;
            return (const unsigned char*)(*cells == 1 ? v_half_glyphs[index] : v_full_glyphs[index]);
        }
    }
    return V_FontGlyph(0xfffd, cells);
}

static int V_IsSurrogate(doom_char_t unit)
{
    return unit >= 0xd800 && unit <= 0xdfff;
}

int V_TextPrefixUnits(const doom_char_t* text, int characters)
{
    int units = 0;
    while (text[units] && characters > 0)
    {
        if (!V_IsSurrogate(text[units++]))
            --characters;
    }
    return units;
}

int V_TextLength(const doom_char_t* text)
{
    int count = 0;
    while (*text)
        if (!V_IsSurrogate(*text++))
            ++count;
    return count;
}

int V_TextColumns(const doom_char_t* text, int units)
{
    const doom_char_t* end = text + units;
    int columns = 0;
    while (text < end && *text && *text != '\n')
    {
        int cells;
        doom_char_t unit = *text++;
        if (V_IsSurrogate(unit))
            continue;
        V_FontGlyph(unit, &cells);
        columns += cells;
    }
    return columns;
}

static void V_DrawTextBox(const doom_textbox_t* box, unsigned char* framebuffer,
                          int channels, const unsigned char* palette,
                          unsigned char* mask, int mask_stride)
{
    const unsigned char ink = 4;
    const doom_char_t* text = box->text;
    int column = 0;
    int row = 0;
    while (*text && row < box->boxheight)
    {
        unsigned int codepoint = *text++;
        if (V_IsSurrogate(codepoint))
            continue;
        if (codepoint == '\n')
        {
            column = 0;
            ++row;
            continue;
        }

        int cells;
        const unsigned char* glyph = V_FontGlyph(codepoint, &cells);
        if (column && cells > box->boxwidth - column)
        {
            column = 0;
            if (++row >= box->boxheight)
                break;
        }
        long long left = box->xoffset + (long long)column * DOOM_TEXT_CELL_WIDTH;
        long long top = box->yoffset + (long long)row * DOOM_TEXT_CELL_HEIGHT;
        int visible_cells = cells > box->boxwidth ? box->boxwidth : cells;
        column += visible_cells;
        if (top >= DOOM_FRAMEBUFFER_HEIGHT)
            break;
        if (left >= DOOM_FRAMEBUFFER_WIDTH || left + cells * DOOM_TEXT_CELL_WIDTH <= 0 ||
            top + DOOM_TEXT_CELL_HEIGHT <= 0 || codepoint == ' ')
            continue;

        for (int y = 0; y < DOOM_TEXT_CELL_HEIGHT; ++y)
        {
            int py = (int)top + y;
            if (py < 0 || py >= DOOM_FRAMEBUFFER_HEIGHT)
                continue;
            for (int x = 0; x < visible_cells * DOOM_TEXT_CELL_WIDTH; ++x)
            {
                int px = (int)left + x;
                if (px < 0 || px >= DOOM_FRAMEBUFFER_WIDTH ||
                    !(glyph[y * cells + x / 8] & (0x80 >> (x % 8))))
                    continue;
                unsigned char* pixel = framebuffer + (py * DOOM_FRAMEBUFFER_WIDTH + px) * channels;
                if (channels == 1)
                    pixel[0] = ink;
                else
                {
                    pixel[0] = palette[ink * 3];
                    pixel[1] = palette[ink * 3 + 1];
                    pixel[2] = palette[ink * 3 + 2];
                    if (channels == 4)
                        pixel[3] = 255;
                }
                if (mask)
                    mask[py * mask_stride + px / 8] |= (unsigned char)(1 << (px % 8));
            }
        }
    }
}

void V_DrawTextBoxes(unsigned char* framebuffer, int channels, const unsigned char* palette,
                     unsigned char* mask, int mask_stride)
{
    if (!last_used_textbox)
        return;
    for (queued_textbox_t* entry = first_textbox; entry; entry = entry->next)
    {
        V_DrawTextBox(&entry->box, framebuffer, channels, palette, mask, mask_stride);
        if (entry == last_used_textbox)
            break;
    }
}
#endif
