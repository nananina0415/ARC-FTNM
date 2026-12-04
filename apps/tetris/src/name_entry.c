#include "name_entry.h"

typedef uint16_t doom_char_t;
#define DOOM_TEXT(text) u ## text
#include "../../doom/src/panel_hangul.h"
#undef DOOM_TEXT

static const uint16_t latin_keys[] = u"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_";
static const uint16_t hangul_keys[] = u"ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎㅏㅐㅑㅒㅓㅔㅕㅖㅗㅛㅜㅠㅡㅣ0123456789 -_";

static int units(const uint16_t *text)
{
    int length = 0;
    while (text[length]) ++length;
    return length;
}

const uint16_t *name_keys(const NameEntry *entry)
{
    return entry->latin ? latin_keys : hangul_keys;
}

int name_key_count(const NameEntry *entry)
{
    return units(name_keys(entry)) + 1;
}

void name_move(NameEntry *entry, int horizontal, int vertical)
{
    const int count = name_key_count(entry);
    const int rows = (count + NAME_COLUMNS - 1) / NAME_COLUMNS;
    const int row = (entry->selection / NAME_COLUMNS + vertical + rows) % rows;
    const int first = row * NAME_COLUMNS;
    const int columns = count - first < NAME_COLUMNS ? count - first : NAME_COLUMNS;
    int col = entry->selection % NAME_COLUMNS;
    if (col >= columns) col = columns - 1;
    entry->selection = first + (col + horizontal + columns) % columns;
}

static panel_hangul_t composition(const NameEntry *entry)
{
    return (panel_hangul_t){entry->initial, entry->vowel, entry->final};
}

static void apply_composition(NameEntry *entry, panel_hangul_step_t step)
{
    int length = units(entry->value) - (entry->initial != 0 || entry->vowel != 0);
    const uint16_t glyph = PanelHangul_Glyph(step.composing);
    if (length + (step.committed != 0) + (glyph != 0) > RECORD_NAME_MAX) return;

    if (step.committed) entry->value[length++] = step.committed;
    if (glyph) entry->value[length++] = glyph;
    entry->value[length] = 0;
    entry->initial = step.composing.initial;
    entry->vowel = step.composing.vowel;
    entry->final = step.composing.final;
}

static bool append(NameEntry *entry, uint16_t letter)
{
    const int length = units(entry->value);
    if (length >= RECORD_NAME_MAX) return false;
    entry->initial = entry->vowel = entry->final = 0;
    entry->value[length] = letter;
    entry->value[length + 1] = 0;
    return true;
}

void name_choose(NameEntry *entry)
{
    const uint16_t letter = name_keys(entry)[entry->selection];
    if (!letter) {
        entry->latin = !entry->latin;
        entry->selection = 0;
        entry->initial = entry->vowel = entry->final = 0;
    } else if (letter >= 0x3131 && letter <= 0x3163) {
        apply_composition(entry, PanelHangul_Type(composition(entry), letter));
    } else {
        append(entry, letter);
    }
}

void name_erase(NameEntry *entry)
{
    if (entry->initial || entry->vowel) {
        apply_composition(entry, (panel_hangul_step_t){PanelHangul_Backspace(composition(entry)), 0});
    } else if (entry->value[0]) {
        entry->value[units(entry->value) - 1] = 0;
    }
}

bool name_type(NameEntry *entry, const char *utf8)
{
    bool changed = false;
    const unsigned char *bytes = (const unsigned char *)utf8;
    while (*bytes) {
        unsigned glyph = *bytes++;
        if (glyph >= 0xe0 && glyph < 0xf0 && (bytes[0] & 0xc0) == 0x80 &&
            (bytes[1] & 0xc0) == 0x80) {
            glyph = (glyph & 15) << 12 | (bytes[0] & 63) << 6 | (bytes[1] & 63);
            bytes += 2;
        }
        if ((glyph >= 'A' && glyph <= 'Z') || (glyph >= 'a' && glyph <= 'z') ||
            (glyph >= '0' && glyph <= '9') || glyph == ' ' || glyph == '-' || glyph == '_' ||
            (glyph >= 0xac00 && glyph <= 0xd7a3) || (glyph >= 0x3131 && glyph <= 0x3163)) {
            changed |= append(entry, (uint16_t)glyph);
        }
    }
    return changed;
}

bool name_confirm(NameEntry *entry)
{
    unsigned first = 0;
    while (entry->value[first] == ' ') ++first;
    if (!entry->value[first]) return false;

    unsigned length = (unsigned)units(entry->value);
    while (entry->value[length - 1] == ' ') --length;
    for (unsigned i = first; i < length; ++i) entry->value[i - first] = entry->value[i];
    entry->value[length - first] = 0;
    return true;
}
