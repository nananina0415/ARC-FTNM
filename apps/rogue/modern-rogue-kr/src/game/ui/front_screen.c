#include <curses.h>
#include <stdlib.h>
#include <string.h>
#include "core/rogue.h"
#include "game/ui/front_screen.h"
#include "game/ui/glyph_bitmap.h"
#include "game/ui/status_panel.h"
#include "platform/pixel_display.h"

enum {
    BOX_TOP = 6, BOX_BOTTOM = DISPLAY_ROWS - 4, BOX_LEFT = 3, BOX_RIGHT = NUMCOLS - 4,
    SCORES_LEFT = 2, SCORES_RIGHT = NUMCOLS - 3,
    BUTTONS_RIGHT = SCORES_RIGHT, BUTTONS_LEFT = BUTTONS_RIGHT - 13,
    SCORES_FIRST = BOX_TOP + 4,
    KEY_COLUMNS = 8, KEY_WIDTH = 8, KEY_GRID_LEFT = (NUMCOLS - KEY_COLUMNS * KEY_WIDTH) / 2,
    KEY_GRID_RIGHT = KEY_GRID_LEFT + KEY_COLUMNS * KEY_WIDTH, KEY_TOP = DUNGEON_ROWS,
    KEY_GRID_END_ROW = HINT_ROW - 1, KEY_CAPACITY = (KEY_GRID_END_ROW - KEY_TOP) * KEY_COLUMNS,
    SLOT_FIRST = BOX_TOP + 2, SLOT_COLUMNS = 2, SLOT_ROWS = SAVE_SLOT_COUNT / SLOT_COLUMNS,
    SLOT_COLUMN_WIDTH = (BOX_RIGHT - BOX_LEFT - 1) / SLOT_COLUMNS
};

_Static_assert(SCORES_FIRST + SCORE_DISPLAY_LIMIT <= BOX_BOTTOM,
               "All score ranks must fit in the title screen");
_Static_assert(SAVE_SLOT_COUNT % SLOT_COLUMNS == 0 && SLOT_FIRST + SLOT_ROWS + 1 < BOX_BOTTOM,
               "All save slots and the legacy entry must fit on one screen");

static SCORE *finished_scores;
static int finished_rank;

void front_set_score_result(SCORE *scores, int rank)
{
    free(finished_scores);
    finished_scores = scores;
    finished_rank = rank;
}

static void draw_glyph(int row, int column, uint16_t glyph, int inverse)
{
    pixel_glyph(column * ASCII_GLYPH_WIDTH, row * GLYPH_SIZE, glyph,
                text_glyph_columns(glyph) * ASCII_GLYPH_WIDTH, inverse);
}

static void text_at(int row, int column, int end, const char *text, int inverse)
{
    while (*text) {
        uint16_t glyph = decode_utf8(&text);
        int width = text_glyph_columns(glyph);
        if (glyph < ' ' || column + width > end)
            break;
        draw_glyph(row, column, glyph, inverse);
        column += width;
    }
    if (inverse)
        while (column < end)
            draw_glyph(row, column++, ' ', TRUE);
}

static void draw_box(int left, int right, int top, int bottom)
{
    for (int column = left; column <= right; ++column) {
        int edge = column == left || column == right;
        draw_glyph(top, column, edge ? '+' : '-', FALSE);
        draw_glyph(bottom, column, edge ? '+' : '-', FALSE);
    }
    for (int row = top + 1; row < bottom; ++row) {
        draw_glyph(row, left, '|', FALSE);
        draw_glyph(row, right, '|', FALSE);
    }
}

static void reset_front_screen(void)
{
    pixel_begin(NUMCOLS * ASCII_GLYPH_WIDTH, DISPLAY_ROWS * GLYPH_SIZE);
    pixel_clear();
}

static void begin_screen(RogueText title)
{
    reset_front_screen();
    text_at(3, BOX_LEFT + 2, BOX_RIGHT, lang_text(title), FALSE);
}

static int read_ui(int *column, int *row)
{
    int key = pixel_read_ui(column, row);
    if (key == PIXEL_CLOSE) {
        if (!game_screen)
            exit(0);
        leave(0);
        return ESCAPE;
    }
    return key;
}

static void score_ending_text(const SCORE *entry, char *text, size_t size)
{
    const char *cause = score_death_cause(entry, FALSE);
    const char *outcome = score_outcome(cause ? 0 : entry->sc_flags);
    if (cause && entry->sc_flags == 3)
        snprintf(text, size, "\xe2\x97\x86 %s", cause);
    else if (cause)
        snprintf(text, size, lang_text(TXT_SCORE_OUTCOME_CAUSE), outcome, cause);
    else
        snprintf(text, size, "%s", outcome);
}

static void score_cell(int row, int start, int end, const char *text, bool right, bool highlight)
{
    if (right)
        start += max(0, end - start - (int)text_width(text));
    text_at(row, start, end, text, highlight);
}

static void draw_scores(const SCORE *scores, int marked)
{
    enum { RANK, POINTS, FLOOR_COLUMN, PLAYER_NAME, ENDING, ELAPSED, COLUMN_COUNT };
    const int widths[COLUMN_COUNT] = {2, 10, 10, 0, 16, ADVENTURE_TIME_COLUMNS};
    const RogueText headers[COLUMN_COUNT] = {
        TXT_NONE, TXT_FRONT_SCORE_POINTS, TXT_FRONT_SCORE_FLOOR,
        TXT_FRONT_SCORE_NAME, TXT_FRONT_SCORE_ENDING, TXT_FRONT_SCORE_ELAPSED
    };
    const bool right_aligned[COLUMN_COUNT] = {true, true, true, false, false, true};
    int first_column = SCORES_LEFT + 2, end_column = SCORES_RIGHT - 1;
    int start[COLUMN_COUNT], end[COLUMN_COUNT], name_width = end_column - first_column;

    for (int col = 0; col < COLUMN_COUNT; ++col)
        if (col != PLAYER_NAME)
            name_width -= widths[col] + 1;
    int column = first_column;
    for (int col = 0; col < COLUMN_COUNT; ++col) {
        start[col] = column;
        int width = col == PLAYER_NAME ? name_width : widths[col];
        end[col] = column + width;
        column = end[col] + 1;
    }

    draw_box(SCORES_LEFT, SCORES_RIGHT, BOX_TOP, BOX_BOTTOM);
    text_at(BOX_TOP + 1, first_column, SCORES_RIGHT, lang_text(TXT_FRONT_SCORES), FALSE);
    int limit = numscores < SCORE_DISPLAY_LIMIT ? (int)numscores : SCORE_DISPLAY_LIMIT;
    if (!scores || limit == 0 || !score_entry_present(&scores[0])) {
        text_at(SCORES_FIRST, first_column, SCORES_RIGHT, lang_text(TXT_FRONT_NO_SCORES), FALSE);
        return;
    }

    int header_row = BOX_TOP + 3;
    draw_glyph(header_row, start[RANK], 0x265b, FALSE);
    for (int col = POINTS; col < COLUMN_COUNT; ++col)
        text_at(header_row, start[col], end[col], lang_text(headers[col]), FALSE);

    for (int i = 0; i < limit && score_entry_present(&scores[i]); ++i) {
        const SCORE *entry = &scores[i];
        int row = SCORES_FIRST + i;
        bool highlight = i == marked;
        char rank[16], points[16], floor[16], ending[MAXSTR], elapsed[32];
        snprintf(rank, sizeof rank, "%d", i + 1);
        snprintf(points, sizeof points, "%d", entry->sc_score);
        snprintf(floor, sizeof floor, "%d", entry->sc_level);
        score_ending_text(entry, ending, sizeof ending);
        format_score_time(entry, elapsed, sizeof elapsed);
        const char *values[COLUMN_COUNT] = {rank, points, floor, entry->sc_name, ending, elapsed};
        if (highlight)
            text_at(row, first_column, end_column, "", TRUE);
        for (int col = 0; col < COLUMN_COUNT; ++col)
            score_cell(row, start[col], end[col], values[col], right_aligned[col], highlight);
    }
}

static void draw_front_title(void)
{
    enum { TITLE_SCALE = 3, TITLE_ROW = BOX_TOP - TITLE_SCALE - 1 };
    const char *title = lang_text(TXT_FRONT_TITLE);
    int title_width = (int)text_width(title) * ASCII_GLYPH_WIDTH * TITLE_SCALE;
    int x = (NUMCOLS * ASCII_GLYPH_WIDTH - title_width) / 2;
    while (*title) {
        uint16_t glyph = decode_utf8(&title);
        int width = text_glyph_columns(glyph) * ASCII_GLYPH_WIDTH;
        pixel_scaled_glyph(x, TITLE_ROW * GLYPH_SIZE, glyph, width, TITLE_SCALE);
        x += width * TITLE_SCALE;
    }
}

static unsigned int utf8_bytes(int glyph)
{
    return glyph == 0 ? 0 : glyph < 0x80 ? 1 : glyph < 0x800 ? 2 : 3;
}


static int front_load_slot(void)
{
    struct save_slot_info slots[SAVE_SLOT_COUNT + 1];
    int recent[SAVE_SLOT_COUNT], order[SAVE_SLOT_COUNT];
    read_save_slot_order(recent);
    for (int slot = 0; slot <= SAVE_SLOT_LEGACY; ++slot)
        read_save_slot(slot, &slots[slot]);
    int count = 0;
    for (int i = 0; i < SAVE_SLOT_COUNT; ++i)
        if (slots[recent[i]].occupied)
            order[count++] = recent[i];
    for (int slot = 0; slot < SAVE_SLOT_COUNT; ++slot)
        if (!slots[slot].occupied)
            order[count++] = slot;

    bool legacy = slots[SAVE_SLOT_LEGACY].occupied;
    int legacy_row = SLOT_FIRST + SLOT_ROWS + 1;
    int selected = 0;
    while (selected < SAVE_SLOT_COUNT && !slots[order[selected]].readable)
        ++selected;
    if (selected == SAVE_SLOT_COUNT && !legacy)
        selected = 0;
    for (;;) {
        begin_screen(TXT_FRONT_LOAD);
        draw_box(BOX_LEFT, BOX_RIGHT, BOX_TOP, BOX_BOTTOM);
        for (int i = 0; i < SAVE_SLOT_COUNT; ++i) {
            int slot = order[i];
            const struct save_slot_info *info = &slots[slot];
            int row = SLOT_FIRST + i % SLOT_ROWS;
            int left = BOX_LEFT + 1 + (i / SLOT_ROWS) * SLOT_COLUMN_WIDTH;
            int right = left + SLOT_COLUMN_WIDTH - 1;
            char number[8];
            snprintf(number, sizeof number, "%2d", slot + 1);
            const char *name = info->readable ? info->name :
                               lang_text(info->occupied ? TXT_SLOT_UNREADABLE : TXT_SLOT_EMPTY);
            draw_glyph(row, left, i == selected ? '>' : ' ', FALSE);
            text_at(row, left + 2, left + 5, number, i == selected);
            text_at(row, left + 5, right, name, i == selected);
        }
        if (legacy) {
            draw_glyph(legacy_row, BOX_LEFT + 1, selected == SAVE_SLOT_COUNT ? '>' : ' ', FALSE);
            text_at(legacy_row, BOX_LEFT + 3, BOX_RIGHT - 1,
                    lang_text(slots[SAVE_SLOT_LEGACY].readable ? TXT_SLOT_LEGACY : TXT_SLOT_UNREADABLE),
                    selected == SAVE_SLOT_COUNT);
        }
#ifdef ROGUE_NNIX
        RogueText hint = TXT_NNIX_SLOT_LOAD_KEYS;
#else
        RogueText hint = TXT_FRONT_LOAD_KEYS;
#endif
        text_at(HINT_ROW, BOX_LEFT, NUMCOLS, lang_text(hint), FALSE);
        pixel_present();
        int column, row;
        int key = read_ui(&column, &row);
        if (key == ESCAPE)
            return SAVE_SLOT_NONE;
        if (key == UI_LEFT || key == UI_RIGHT || key == 'h' || key == 'l') {
            if (selected < SAVE_SLOT_COUNT)
                selected = (selected + SLOT_ROWS) % SAVE_SLOT_COUNT;
        } else if (key == UI_UP || key == 'k') {
            if (selected == SAVE_SLOT_COUNT)
                selected = SLOT_ROWS - 1;
            else if (selected % SLOT_ROWS == 0)
                selected += SLOT_ROWS - 1;
            else
                --selected;
        } else if (key == UI_DOWN || key == 'j') {
            if (selected == SAVE_SLOT_COUNT)
                selected = 0;
            else if (selected % SLOT_ROWS == SLOT_ROWS - 1)
                selected = legacy ? SAVE_SLOT_COUNT : selected - SLOT_ROWS + 1;
            else
                ++selected;
        } else if (key == UI_CLICK && column > BOX_LEFT && column < BOX_RIGHT) {
            if (row >= SLOT_FIRST && row < SLOT_FIRST + SLOT_ROWS) {
                int side = (column - BOX_LEFT - 1) / SLOT_COLUMN_WIDTH;
                if (side < SLOT_COLUMNS) {
                    selected = side * SLOT_ROWS + row - SLOT_FIRST;
                    key = '\n';
                }
            } else if (legacy && row == legacy_row) {
                selected = SAVE_SLOT_COUNT;
                key = '\n';
            }
        }
        int slot = selected == SAVE_SLOT_COUNT ? SAVE_SLOT_LEGACY : order[selected];
        if (key == '\n' && slots[slot].readable)
            return slot;
    }
}

int front_menu(int *load_slot, const char *error)
{
    static const RogueText buttons[] = {TXT_GAME_NEW, TXT_FRONT_LOAD, TXT_GAME_QUIT};
    enum { BUTTON_COUNT = sizeof buttons / sizeof *buttons,
           BUTTONS_BOTTOM = BOX_TOP - 1, BUTTONS_TOP = BUTTONS_BOTTOM - BUTTON_COUNT - 1 };
    int selected = FRONT_NEW, action = FRONT_QUIT;
    SCORE *scores = finished_scores;
    int marked = scores ? finished_rank : -1;
    finished_scores = NULL;
    if (!scores) {
        scores = calloc(numscores, sizeof *scores);
        if (scores)
            rd_score(scores);
    }
    for (;;) {
        reset_front_screen();
        draw_front_title();
        draw_scores(scores, marked);
        draw_box(BUTTONS_LEFT, BUTTONS_RIGHT, BUTTONS_TOP, BUTTONS_BOTTOM);
        for (int i = 0; i < BUTTON_COUNT; ++i) {
            int row = BUTTONS_TOP + 1 + i;
            int active = selected == i;
            draw_glyph(row, BUTTONS_LEFT + 1, active ? '>' : ' ', FALSE);
            text_at(row, BUTTONS_LEFT + 3, BUTTONS_RIGHT - 1, lang_text(buttons[i]), active);
        }
        if (error)
            text_at(BOX_BOTTOM + 1, BOX_LEFT, BOX_RIGHT, error, FALSE);
        text_at(HINT_ROW, BOX_LEFT, NUMCOLS, lang_text(TXT_FRONT_MENU_KEYS), FALSE);
        pixel_present();
        int column, row;
        int key = read_ui(&column, &row);
        if (key == ESCAPE)
            break;
        if (key == UI_UP || key == UI_DOWN || key == 'k' || key == 'j') {
            int step = key == UI_UP || key == 'k' ? -1 : 1;
            selected = (selected + step + BUTTON_COUNT) % BUTTON_COUNT;
        }
        if (key == UI_CLICK && column > BUTTONS_LEFT && column < BUTTONS_RIGHT &&
            row > BUTTONS_TOP && row < BUTTONS_BOTTOM) {
            selected = row - BUTTONS_TOP - 1;
            key = '\n';
        }
        if (key == '\n') {
            if (selected == FRONT_LOAD) {
                *load_slot = front_load_slot();
                if (*load_slot == SAVE_SLOT_NONE)
                    continue;
            }
            action = selected;
            break;
        }
    }
    free(scores);
    return action;
}

enum { KEY_MODE = 0x20000, KEY_ERASE, KEY_DONE, KEY_COMMIT };

struct name_syllable {
    uint16_t initial, vowel, tail;
};

struct name_jamo_step {
    struct name_syllable pending;
    uint16_t committed;
};

struct name_editor {
    char *name;
    size_t capacity;
    unsigned int columns;
    struct name_syllable syllable;
    bool allow_empty, masked;
};

static const uint16_t initials[] = u"ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ";
static const uint16_t basic_vowels[] = u"ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅛㅜㅠㅡㅣ";
static const uint16_t vowels[] = u"ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ";
static const uint16_t finals[] = u" ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ";

static const uint16_t vowel_pairs[] = u"ㅗㅏㅘㅗㅐㅙㅗㅣㅚㅜㅓㅝㅜㅔㅞㅜㅣㅟㅡㅣㅢ";
static const uint16_t final_pairs[] = u"ㄱㅅㄳㄴㅈㄵㄴㅎㄶㄹㄱㄺㄹㅁㄻㄹㅂㄼㄹㅅㄽㄹㅌㄾㄹㅍㄿㄹㅎㅀㅂㅅㅄ";
static const char latin_keys[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const char common_keys[] = "0123456789 ";

enum {
    VOWEL_COUNT = sizeof vowels / sizeof *vowels - 1,
    TAIL_COUNT = sizeof finals / sizeof *finals - 1,
    COMMON_KEY_COUNT = sizeof common_keys - 1,
    HANGUL_KEY_COUNT = sizeof initials / sizeof *initials - 1 +
                       sizeof basic_vowels / sizeof *basic_vowels - 1 + COMMON_KEY_COUNT + 4,
    LATIN_KEY_COUNT = sizeof latin_keys - 1 + COMMON_KEY_COUNT + 3
};

_Static_assert(HANGUL_KEY_COUNT <= KEY_CAPACITY,
               "The Hangul keys must fit in the status panel");
_Static_assert(LATIN_KEY_COUNT <= KEY_CAPACITY,
               "The Latin keys must fit in the status panel");

static int name_keys(int *keys, bool hangul)
{
    int count = 0;
    if (hangul) {
        for (const uint16_t *key = initials; *key; ++key)
            keys[count++] = *key;
        for (const uint16_t *key = basic_vowels; *key; ++key)
            keys[count++] = *key;
    } else {
        for (const char *key = latin_keys; *key; ++key)
            keys[count++] = *key;
    }
    for (const char *key = common_keys; *key; ++key)
        keys[count++] = *key;
    keys[count++] = KEY_MODE;
    keys[count++] = KEY_ERASE;
    if (hangul)
        keys[count++] = KEY_COMMIT;
    keys[count++] = KEY_DONE;
    return count;
}

static void draw_name_key(int first_row, int index, int key, bool selected, int columns)
{
    int row = first_row + index / columns;
    int left = (NUMCOLS - columns * KEY_WIDTH) / 2;
    int col = left + KEY_WIDTH * (index % columns);
    draw_glyph(row, col, selected ? '>' : ' ', FALSE);
    RogueText label = TXT_NONE;
    if (key == KEY_MODE) label = TXT_NAME_MODE;
    if (key == KEY_ERASE) label = TXT_NAME_ERASE;
    if (key == KEY_DONE) label = TXT_NAME_DONE;
    if (key == KEY_COMMIT) label = TXT_NAME_COMMIT;
    if (key == ' ') label = TXT_NAME_SPACE;
    if (label != TXT_NONE)
        text_at(row, col + 1, col + KEY_WIDTH - 1, lang_text(label), selected);
    else
        draw_glyph(row, col + 2, (uint16_t)key, selected);
}

static int move_name_key(int selected, int count, int direction, int columns)
{
    int row = selected / columns;
    int column = selected % columns;
    if (direction == UI_LEFT || direction == UI_RIGHT) {
        int remaining_keys = count - row * columns;
        int row_size = remaining_keys < columns ? remaining_keys : columns;
        int step = direction == UI_LEFT ? -1 : 1;
        column = (column + step + row_size) % row_size;
    } else {
        int column_size = (count - column + columns - 1) / columns;
        int step = direction == UI_UP ? -1 : 1;
        row = (row + step + column_size) % column_size;
    }
    return row * columns + column;
}

static int jamo_index(const uint16_t *alphabet, uint16_t key)
{
    for (int i = 0; alphabet[i]; ++i)
        if (alphabet[i] == key)
            return i;
    return -1;
}

static uint16_t syllable_glyph(struct name_syllable syllable)
{
    if (!syllable.initial)
        return syllable.vowel;
    if (!syllable.vowel)
        return syllable.initial;
    int initial = jamo_index(initials, syllable.initial);
    int vowel = jamo_index(vowels, syllable.vowel);
    int tail = syllable.tail ? jamo_index(finals, syllable.tail) : 0;
    return (uint16_t)(0xac00 + (initial * VOWEL_COUNT + vowel) * TAIL_COUNT + tail);
}

static uint16_t combine_jamo(const uint16_t *pairs, uint16_t first, uint16_t second)
{
    for (; *pairs; pairs += 3)
        if (pairs[0] == first && pairs[1] == second)
            return pairs[2];
    return 0;
}

static const uint16_t *jamo_parts(const uint16_t *pairs, uint16_t combined)
{
    for (; *pairs; pairs += 3)
        if (pairs[2] == combined)
            return pairs;
    return NULL;
}

static struct name_jamo_step compose_name_jamo(struct name_syllable syllable, uint16_t key)
{
    if (key >= u'ㅏ') {
        if (!syllable.vowel &&
            (!syllable.initial || jamo_index(initials, syllable.initial) >= 0)) {
            syllable.vowel = key;
            return (struct name_jamo_step){syllable, 0};
        }
        if (syllable.tail) {
            const uint16_t *parts = jamo_parts(final_pairs, syllable.tail);
            uint16_t next_initial = parts ? parts[1] : syllable.tail;
            syllable.tail = parts ? parts[0] : 0;
            return (struct name_jamo_step){{next_initial, key, 0}, syllable_glyph(syllable)};
        }
        uint16_t combined = combine_jamo(vowel_pairs, syllable.vowel, key);
        if (combined) {
            syllable.vowel = combined;
            return (struct name_jamo_step){syllable, 0};
        }
        return (struct name_jamo_step){{0, key, 0}, syllable_glyph(syllable)};
    }

    if (syllable.initial && syllable.vowel) {
        uint16_t tail = syllable.tail ? combine_jamo(final_pairs, syllable.tail, key) : key;
        if (tail && jamo_index(finals, tail) > 0) {
            syllable.tail = tail;
            return (struct name_jamo_step){syllable, 0};
        }
    }
    return (struct name_jamo_step){{key, 0, 0}, syllable_glyph(syllable)};
}

static void append_name_key(struct name_editor *editor, int key)
{
    append_text_character(editor->name, editor->capacity, editor->columns, key);
}

static void commit_name_syllable(struct name_editor *editor)
{
    append_name_key(editor, syllable_glyph(editor->syllable));
    editor->syllable = (struct name_syllable){0};
}

static void type_name_jamo(struct name_editor *editor, uint16_t key)
{
    struct name_jamo_step step = compose_name_jamo(editor->syllable, key);
    uint16_t pending = syllable_glyph(step.pending);
    unsigned int added_columns = (step.committed ? text_glyph_columns(step.committed) : 0) +
                                 (pending ? text_glyph_columns(pending) : 0);
    if (text_width(editor->name) + added_columns > editor->columns ||
        strlen(editor->name) + utf8_bytes(step.committed) + utf8_bytes(pending) >= editor->capacity)
        return;
    append_name_key(editor, step.committed);
    editor->syllable = step.pending;
}

static void erase_name_input(struct name_editor *editor)
{
    struct name_syllable *syllable = &editor->syllable;
    if (syllable->tail) {
        const uint16_t *parts = jamo_parts(final_pairs, syllable->tail);
        syllable->tail = parts ? parts[0] : 0;
    } else if (syllable->vowel) {
        const uint16_t *parts = jamo_parts(vowel_pairs, syllable->vowel);
        syllable->vowel = parts ? parts[0] : 0;
    } else if (syllable->initial) {
        syllable->initial = 0;
    } else {
        remove_text_character(editor->name);
    }
}

static void trim_name(char *name)
{
    size_t length = strlen(name);
    while (length && name[length - 1] == ' ')
        name[--length] = '\0';
    const char *start = name;
    while (*start == ' ')
        ++start;
    memmove(name, start, strlen(start) + 1);
}

static bool edit_name(struct name_editor *editor, const char *fallback,
                      void (*draw)(const char *, const void *), const void *context, bool *leave_panel)
{
    bool hangul = lang_current() == LANG_KO;
    editor->syllable = (struct name_syllable){0};
    int selected = fallback || editor->allow_empty ? -1 : 0, keys[KEY_CAPACITY];
    int columns = leave_panel ? NUMCOLS / KEY_WIDTH : KEY_COLUMNS;
    int grid_left = (NUMCOLS - columns * KEY_WIDTH) / 2;
    int grid_right = grid_left + columns * KEY_WIDTH;
    int grid_end = leave_panel ? HINT_ROW : KEY_GRID_END_ROW;
    bool accepted = FALSE, empty = FALSE;
    if (!leave_panel)
        reset_front_screen();
    pixel_text_input(TRUE);
    for (;;) {
        char preview[MAXSTR];
        int pending = syllable_glyph(editor->syllable);
        snprintf(preview, editor->capacity, "%s",
                 *editor->name || pending || !fallback ? editor->name : fallback);
        append_text_character(preview, editor->capacity, editor->columns, pending);
        if (editor->masked) {
            size_t columns = text_width(preview);
            memset(preview, '*', columns);
            preview[columns] = '\0';
        }
        draw(preview, context);
        int count = name_keys(keys, hangul);
        if (selected < 0)
            selected = count - 1;
        int first_row = grid_end - (count + columns - 1) / columns;
        for (int i = 0; i < count; ++i)
            draw_name_key(first_row, i, keys[i], i == selected, columns);
#ifdef ROGUE_NNIX
        RogueText hint = leave_panel ? TXT_NNIX_TEXT_HINT : TXT_NNIX_TEXT_DONE;
#else
        RogueText hint = empty ? TXT_NAME_REQUIRED : TXT_NAME_KEYS;
#endif
        text_at(HINT_ROW, BOX_LEFT, NUMCOLS, lang_text(hint), FALSE);
        pixel_present();
        int column, row;
        int key = read_ui(&column, &row);
        if (key == ESCAPE)
            break;
        if (key == UI_LEFT || key == UI_RIGHT || key == UI_UP || key == UI_DOWN) {
            selected = move_name_key(selected, count, key, columns);
            continue;
        }
        if (key == UI_CLICK) {
            if (column < grid_left || column >= grid_right ||
                row < first_row || row >= grid_end)
                continue;
            int index = (row - first_row) * columns + (column - grid_left) / KEY_WIDTH;
            if (index >= count)
                continue;
            selected = index;
            key = '\n';
        }
        if (key == '\t') {
            if (leave_panel) {
                *leave_panel = TRUE;
                break;
            }
            selected = count - 1;
            continue;
        }
        if (key == '\n')
            key = keys[selected];
        if (key == KEY_DONE) {
            commit_name_syllable(editor);
            trim_name(editor->name);
            if (!*editor->name && fallback)
                snprintf(editor->name, editor->capacity, "%s", fallback);
            if (*editor->name || editor->allow_empty) {
                accepted = TRUE;
                break;
            }
            empty = TRUE;
            continue;
        }
        empty = FALSE;
        if (key == KEY_MODE) {
            commit_name_syllable(editor);
            selected = 0;
            hangul = !hangul;
        } else if (key == KEY_ERASE || key == 8 || key == 127) {
            erase_name_input(editor);
        } else if (key >= u'ㄱ' && key <= u'ㅣ') {
            type_name_jamo(editor, key);
        } else {
            commit_name_syllable(editor);
            if (key != KEY_COMMIT)
                append_name_key(editor, key);
        }
    }
    pixel_text_input(FALSE);
    return accepted;
}

#ifdef ROGUE_NNIX
static void draw_panel_name(const char *preview, const void *context)
{
    refresh_game_window(game_screen);
    for (int row = DUNGEON_ROWS; row < HINT_ROW; ++row)
        text_at(row, 0, NUMCOLS, "", TRUE);
    text_at(DUNGEON_ROWS, 2, NUMCOLS, context, TRUE);
    text_at(DUNGEON_ROWS + 1, 2, NUMCOLS, preview, TRUE);
}

enum text_panel_result front_edit_panel_text(char *value, size_t capacity, const char *label)
{
    struct name_editor editor = {.name = value, .capacity = capacity, .columns = NUMCOLS - 4};
    bool leave_panel = FALSE;
    if (edit_name(&editor, NULL, draw_panel_name, label, &leave_panel))
        return TEXT_PANEL_ACCEPTED;
    return leave_panel ? TEXT_PANEL_LEAVE : TEXT_PANEL_CANCELLED;
}
#endif


struct identity_prompt { RogueText title; bool warn; bool invalid; };

static void draw_identity(const char *preview, const void *context)
{
    const struct identity_prompt *prompt = context;
    begin_screen(prompt->title);
    draw_box(BOX_LEFT, BOX_RIGHT, BOX_TOP, KEY_TOP - 2);
    text_at(BOX_TOP + 2, BOX_LEFT + 2, BOX_RIGHT - 1, preview, TRUE);
    if (prompt->warn) {
        text_at(BOX_TOP + 4, BOX_LEFT + 2, BOX_RIGHT, lang_text(TXT_SAVE_PASSWORD_PLAIN), FALSE);
        text_at(BOX_TOP + 5, BOX_LEFT + 2, BOX_RIGHT, lang_text(TXT_SAVE_PASSWORD_PRIVATE), FALSE);
        text_at(BOX_TOP + 6, BOX_LEFT + 2, BOX_RIGHT, lang_text(TXT_SAVE_PASSWORD_SKIP), FALSE);
    }
    if (prompt->invalid)
        text_at(BOX_TOP + 4, BOX_LEFT + 2, BOX_RIGHT, lang_text(TXT_SAVE_PASSWORD_WRONG), FALSE);
}

bool front_new_game_name(char name[SAVE_SLOT_NAME_BYTES], const char *default_name)
{
    struct name_editor editor = {.name = name, .capacity = SAVE_SLOT_NAME_BYTES,
                                 .columns = SCORE_NAME_COLUMNS};
    struct identity_prompt prompt = {.title = TXT_NEW_GAME_NAME};
    return edit_name(&editor, default_name, draw_identity, &prompt, NULL);
}

bool front_new_game_password(char password[SAVE_PASSWORD_BYTES])
{
    struct name_editor editor = {.name = password, .capacity = SAVE_PASSWORD_BYTES,
                                 .columns = 32, .allow_empty = TRUE, .masked = TRUE};
    struct identity_prompt prompt = {.title = TXT_SAVE_PASSWORD_NEW, .warn = TRUE};
    return edit_name(&editor, NULL, draw_identity, &prompt, NULL);
}

bool front_check_save_password(const char *password)
{
    char entered[SAVE_PASSWORD_BYTES] = "";
    struct name_editor editor = {.name = entered, .capacity = sizeof entered,
                                 .columns = 32, .masked = TRUE};
    struct identity_prompt prompt = {.title = TXT_SAVE_PASSWORD_CHECK};
    while (edit_name(&editor, NULL, draw_identity, &prompt, NULL)) {
        if (strcmp(entered, password) == 0)
            return TRUE;
        entered[0] = '\0';
        prompt.invalid = TRUE;
    }
    return FALSE;
}
