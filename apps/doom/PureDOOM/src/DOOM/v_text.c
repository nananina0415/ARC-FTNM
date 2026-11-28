#include "v_text.h"
#include "v_font.h"
#include "doom_config.h"
#include "i_system.h"

#ifdef DOOM_USE_VGA_SIZE
typedef struct queued_textbox_s
{
    doom_textbox_t box;
    char* storage;
    int capacity;
    struct queued_textbox_s* next;
} queued_textbox_t;

static queued_textbox_t* first_textbox;
static queued_textbox_t* last_used_textbox;

void V_ClearTextBoxes(void)
{
    last_used_textbox = 0;
}

void V_PushTextRange(const doom_textbox_t* box, int bytes)
{
    if (!box || !box->text || bytes <= 0 || box->boxwidth <= 0 || box->boxheight <= 0)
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
    if (entry->capacity <= bytes)
    {
        if (bytes >= DOOM_MAXINT)
        {
            I_Error("Text box string is too large");
            return;
        }
        int capacity = bytes + 1;
        if (entry->capacity <= DOOM_MAXINT / 2 && capacity < entry->capacity * 2)
            capacity = entry->capacity * 2;
        char* storage = (char*)doom_malloc(capacity);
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
    doom_memcpy(entry->storage, box->text, bytes);
    entry->storage[bytes] = 0;
    entry->box = *box;
    entry->box.text = entry->storage;
    last_used_textbox = entry;
}

void doom_push_textbox(const doom_textbox_t* box)
{
    if (box && box->text)
        V_PushTextRange(box, doom_strlen(box->text));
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

static unsigned int V_NextCodepoint(const char** cursor)
{
    const unsigned char* input = (const unsigned char*)*cursor;
    unsigned int first = *input++;
    ++*cursor;
    if (first < 0x80)
        return first;
    if (first < 0xc2 || first > 0xf4)
        return 0xfffd;
    int count = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
    unsigned int value = first & (0x7f >> (count + 1));
    for (int i = 0; i < count; ++i)
    {
        if ((input[i] & 0xc0) != 0x80)
            return 0xfffd;
        value = (value << 6) | (input[i] & 0x3f);
    }
    *cursor += count;
    if ((count == 2 && value < 0x800) || (count == 3 && value < 0x10000) ||
        (value >= 0xd800 && value <= 0xdfff) || value > 0x10ffff)
        return 0xfffd;
    return value;
}

int V_TextPrefixBytes(const char* text, int characters)
{
    const char* cursor = text;
    while (*cursor && characters-- > 0)
        V_NextCodepoint(&cursor);
    return (int)(cursor - text);
}

int V_TextLength(const char* text)
{
    int count = 0;
    while (*text)
    {
        V_NextCodepoint(&text);
        ++count;
    }
    return count;
}

int V_TextColumns(const char* text, int bytes)
{
    const char* end = text + bytes;
    int columns = 0;
    while (text < end && *text && *text != '\n')
    {
        int cells;
        V_FontGlyph(V_NextCodepoint(&text), &cells);
        columns += cells;
    }
    return columns;
}

static void V_DrawTextBox(const doom_textbox_t* box, unsigned char* framebuffer,
                          int channels, const unsigned char* palette)
{
    const unsigned char ink = 4;
    const char* text = box->text;
    int column = 0;
    int row = 0;
    while (*text && row < box->boxheight)
    {
        unsigned int codepoint = V_NextCodepoint(&text);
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
            }
        }
    }
}

void V_DrawTextBoxes(unsigned char* framebuffer, int channels, const unsigned char* palette)
{
    if (!last_used_textbox)
        return;
    for (queued_textbox_t* entry = first_textbox; entry; entry = entry->next)
    {
        V_DrawTextBox(&entry->box, framebuffer, channels, palette);
        if (entry == last_used_textbox)
            break;
    }
}
#endif
