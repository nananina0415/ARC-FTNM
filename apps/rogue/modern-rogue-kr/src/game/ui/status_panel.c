#include <curses.h>
#include <string.h>
#include "core/rogue.h"
#include "game/ui/glyph_bitmap.h"
#include "game/ui/status_panel.h"
#include "platform/pixel_display.h"

enum {
    INVENTORY_TAB, MESSAGES_TAB, HELP_TAB, OPTIONS_TAB, GAME_TAB, TAB_COUNT
};
enum { NEW_GAME_ACTION = 256 };
enum panel_focus {
    MAP_FOCUS, TAB_LIST_FOCUS, CONTENT_FOCUS
};
enum {
    TAB_SEPARATOR = 10, STATUS_SEPARATOR = NUMCOLS - 25,
    CONTENT_START = TAB_SEPARATOR + 2, CONTENT_END = STATUS_SEPARATOR - 1,
    CONTENT_WIDTH = CONTENT_END - CONTENT_START,
    MESSAGE_LINE_CAPACITY = 64,
    MARQUEE_START_MS = 600, MARQUEE_STEP_MS = 140, MARQUEE_END_MS = 850
};

static const RogueText tabs[TAB_COUNT] = {TXT_TAB_INVENTORY, TXT_TAB_MESSAGES, TXT_TAB_HELP, TXT_TAB_SETTINGS, TXT_TAB_GAME};
static const struct {
    RogueText label;
    int command;
} game_actions[] = {
    {TXT_GAME_CONTINUE, 0}, {TXT_GAME_NEW, NEW_GAME_ACTION},
    {TXT_GAME_SAVE_EXIT, 'S'}, {TXT_GAME_QUIT, 'Q'}
};
static const RogueText hunger_names[] = {TXT_HUNGER_NORMAL, TXT_HUNGER_HUNGRY, TXT_HUNGER_WEAK, TXT_HUNGER_FAINT};
static uint16_t message_lines[MESSAGE_LINE_CAPACITY][CONTENT_WIDTH + 1];
static int next_message_line, message_line_count;
static int active_tab = MESSAGES_TAB;
static enum panel_focus focus = MAP_FOCUS;
static int selected_row = -1, first_visible_row, content_row_count;
static uint64_t selection_started;
static int next_redraw_ms;

static void reset_content_position(void)
{
    selected_row = active_tab == MESSAGES_TAB ? -1 : 0;
    first_visible_row = 0;
    selection_started = pixel_ticks();
}

void reset_status_panel(void)
{
    active_tab = MESSAGES_TAB;
    focus = MAP_FOCUS;
    reset_content_position();
    content_row_count = 0;
    next_redraw_ms = 0;
}

static void select_content_row(int row)
{
    if (row < 0 || row >= content_row_count)
        return;
    selected_row = row;
    int last_page_start = max(0, content_row_count - PANEL_ROWS);
    int centered_start = max(0, row - PANEL_ROWS / 2);
    first_visible_row = centered_start < last_page_start ? centered_start : last_page_start;
    selection_started = pixel_ticks();
}

static const uint16_t *wrap_message_line(const uint16_t *text, uint16_t *line)
{
    int length = 0, columns = CONTENT_WIDTH, last_space = 0;
    while (text[length] && text[length] != '\n') {
        int width = text_glyph_columns(text[length]);
        if (width > columns)
            break;
        if (text[length] == ' ' && length && text[length - 1] != ' ')
            last_space = length;
        columns -= width;
        ++length;
    }
    if (text[length] > ' ' && last_space)
        length = last_space;
    memcpy(line, text, length * sizeof *line);
    line[length] = 0;
    text += length;
    while (*text == ' ')
        ++text;
    if (*text == '\n')
        ++text;
    return text;
}

void clear_panel_messages(void)
{
    next_message_line = message_line_count = 0;
    if (active_tab == MESSAGES_TAB)
        reset_content_position();
}

void append_panel_message(const uint16_t *text)
{
    while (*text) {
        text = wrap_message_line(text, message_lines[next_message_line]);
        next_message_line = (next_message_line + 1) % MESSAGE_LINE_CAPACITY;
        if (message_line_count < MESSAGE_LINE_CAPACITY)
            ++message_line_count;
    }
}

void select_messages_tab(void)
{
    active_tab = MESSAGES_TAB;
    reset_content_position();
}

static void draw_glyph(int row, int column, uint16_t glyph, int width, int invert)
{
    pixel_glyph(column * ASCII_GLYPH_WIDTH, row * GLYPH_SIZE,
                glyph, width * ASCII_GLYPH_WIDTH, invert);
}

static void draw_text(int row, int start, int end, const uint16_t *text, int invert)
{
    int column = start;
    while (*text) {
        int width = text_glyph_columns(*text);
        if (column + width > end)
            break;
        draw_glyph(row, column, *text++, width, invert);
        column += width;
    }
    if (invert)
        while (column < end)
            draw_glyph(row, column++, ' ', 1, TRUE);
}

static void draw_label(int row, int start, int end, const char *text, int invert)
{
    uint16_t line[NUMCOLS + 1];
    decode_text_line(line, text, end - start);
    draw_text(row, start, end, line, invert);
}

static int content_row_visible(int row)
{
    return row >= first_visible_row && row < first_visible_row + PANEL_ROWS;
}

static const uint16_t *scroll_selected_text(const uint16_t *line, int width)
{
    int steps = 0;
    while (width > CONTENT_WIDTH)
        width -= text_glyph_columns(line[steps++]);
    if (!steps)
        return line;

    uint64_t elapsed = pixel_ticks() - selection_started;
    uint64_t end_at = MARQUEE_START_MS + (uint64_t)(steps - 1) * MARQUEE_STEP_MS;
    if (elapsed < MARQUEE_START_MS) {
        next_redraw_ms = (int)(MARQUEE_START_MS - elapsed);
    } else if (elapsed < end_at) {
        int step = (int)((elapsed - MARQUEE_START_MS) / MARQUEE_STEP_MS) + 1;
        next_redraw_ms = (int)(MARQUEE_START_MS + (uint64_t)step * MARQUEE_STEP_MS - elapsed);
        return line + step;
    } else if (elapsed < end_at + MARQUEE_END_MS) {
        next_redraw_ms = (int)(end_at + MARQUEE_END_MS - elapsed);
        return line + steps;
    }
    return line;
}

static void draw_content_entry(int index, const char *text)
{
    int row = DUNGEON_ROWS + index - first_visible_row;
    if (focus == CONTENT_FOCUS && index == selected_row) {
        uint16_t line[MAXSTR];
        int width = decode_text_line(line, text, MAXSTR - 1);
        draw_text(row, CONTENT_START, CONTENT_END, scroll_selected_text(line, width),
                  active_tab == GAME_TAB);
    } else {
        draw_label(row, CONTENT_START, CONTENT_END, text, FALSE);
    }
}

static int player_defense(void)
{
    return 10 - (cur_armor ? cur_armor->o_arm : pstats.s_arm);
}

void status(void)
{
    if (stat_msg)
        msg(lang_text(TXT_STATS_SUMMARY),
            level, purse, pstats.s_hpt, max_hp, pstats.s_str, max_stats.s_str,
            player_defense(), pstats.s_lvl, pstats.s_exp, lang_text(hunger_names[hungry_state]));
}

static void draw_stats(void)
{
    enum { STAT_TEXT_BYTES = 3 * (NUMCOLS - STATUS_SEPARATOR) };
    char stats[PANEL_ROWS][STAT_TEXT_BYTES];
    char weapon[STAT_TEXT_BYTES];
    if (cur_weapon)
        format_inventory_name(cur_weapon, weapon, sizeof weapon, FALSE);
    snprintf(stats[0], sizeof stats[0], lang_text(TXT_STATS_FLOOR), level);
    snprintf(stats[1], sizeof stats[1], lang_text(TXT_STATS_GOLD), purse);
    snprintf(stats[2], sizeof stats[2], lang_text(TXT_STATS_XP_LEVEL), pstats.s_exp, pstats.s_lvl);
    if (hungry_state)
        snprintf(stats[3], sizeof stats[3], lang_text(TXT_STATS_HEALTH_WITH_HUNGER),
                 pstats.s_hpt, max_hp, lang_text(hunger_names[hungry_state]));
    else
        snprintf(stats[3], sizeof stats[3], lang_text(TXT_STATS_HEALTH), pstats.s_hpt, max_hp);
    snprintf(stats[4], sizeof stats[4], lang_text(TXT_STATS_STRENGTH), pstats.s_str, max_stats.s_str);
    snprintf(stats[5], sizeof stats[5], lang_text(TXT_STATS_DEFENSE), player_defense());
    snprintf(stats[6], sizeof stats[6], lang_text(TXT_STATS_WEAPON),
             cur_weapon ? weapon : lang_text(TXT_LABEL_NONE));

    for (int i = 0; i < PANEL_ROWS; ++i)
        draw_label(DUNGEON_ROWS + i, STATUS_SEPARATOR + 2, NUMCOLS, stats[i], FALSE);
}

static int draw_current_messages(const uint16_t *message)
{
    uint16_t line[CONTENT_WIDTH + 1];
    int total = message_line_count;
    for (const uint16_t *text = message; *text; ++total)
        text = wrap_message_line(text, line);
    if (selected_row < 0) {
        first_visible_row = total > PANEL_ROWS ? total - PANEL_ROWS : 0;
        if (focus == CONTENT_FOCUS && total)
            selected_row = total - 1;
    }
    int start = first_visible_row;
    int end = start + PANEL_ROWS;
    for (int i = start; i < message_line_count && i < end; ++i) {
        int index = (next_message_line - message_line_count + i + MESSAGE_LINE_CAPACITY) %
                    MESSAGE_LINE_CAPACITY;
        draw_text(DUNGEON_ROWS + i - start, CONTENT_START, CONTENT_END, message_lines[index], FALSE);
    }
    for (int i = message_line_count; *message && i < end; ++i) {
        message = wrap_message_line(message, line);
        if (i >= start)
            draw_text(DUNGEON_ROWS + i - start, CONTENT_START, CONTENT_END, line, FALSE);
    }
    return total;
}

static int draw_tab_entries(void)
{
    char text[MAXSTR];
    int count = 0;
    switch (active_tab) {
    case INVENTORY_TAB:
        for (THING *item = pack; item; item = next(item), ++count) {
            if (!content_row_visible(count))
                continue;
            char name[MAXSTR];
            format_inventory_name(item, name, sizeof name, TRUE);
            snprintf(text, sizeof text, "%c) %s", item->o_packch, name);
            draw_content_entry(count, text);
        }
        if (!count)
            draw_label(DUNGEON_ROWS, CONTENT_START, CONTENT_END, lang_text(TXT_INVENTORY_EMPTY), FALSE);
        break;
    case HELP_TAB:
        for (const struct localized_help *help = helpstr; help->h_desc; ++help) {
            if (!help->h_print)
                continue;
            if (content_row_visible(count)) {
                snprintf(text, sizeof text, "%-4s%s",
                         help->h_ch ? unctrl(help->h_ch) : "", lang_text(help->h_desc));
                draw_content_entry(count, text);
            }
            ++count;
        }
        break;
    case OPTIONS_TAB:
        while (panel_option_summary(count, text, sizeof text)) {
            if (content_row_visible(count))
                draw_content_entry(count, text);
            ++count;
        }
        break;
    case GAME_TAB:
        count = sizeof game_actions / sizeof *game_actions;
        for (int i = first_visible_row; i < count && content_row_visible(i); ++i)
            draw_content_entry(i, lang_text(game_actions[i].label));
        break;
    }
    return count;
}

void draw_panel_hint(const char *hint)
{
    for (int column = 0; column < NUMCOLS; ++column)
        draw_glyph(HINT_ROW, column, ' ', 1, FALSE);
    draw_label(HINT_ROW, 0, NUMCOLS, hint, FALSE);
}

void draw_status_panel(const uint16_t *message, const char *hint)
{
    for (int i = 0; i < PANEL_ROWS; ++i) {
        draw_glyph(DUNGEON_ROWS + i, TAB_SEPARATOR, '|', 1, FALSE);
        draw_glyph(DUNGEON_ROWS + i, STATUS_SEPARATOR, '|', 1, FALSE);
    }
    for (int i = 0; i < TAB_COUNT; ++i) {
        int selected = i == active_tab;
        draw_glyph(DUNGEON_ROWS + i, 0, selected && focus != CONTENT_FOCUS ? '>' : ' ', 1, selected);
        draw_label(DUNGEON_ROWS + i, 1, TAB_SEPARATOR, lang_text(tabs[i]), selected);
    }

    next_redraw_ms = -1;
    content_row_count = active_tab == MESSAGES_TAB ? draw_current_messages(message) : draw_tab_entries();
    if (focus == CONTENT_FOCUS && content_row_count)
        draw_glyph(DUNGEON_ROWS + selected_row - first_visible_row, CONTENT_START - 1, '>', 1, FALSE);
    draw_stats();

    if (!hint) {
        if (focus == MAP_FOCUS)
            hint = lang_text(TXT_HINT_MAP);
        else if (focus == TAB_LIST_FOCUS)
            hint = lang_text(TXT_HINT_TAB_LIST);
        else if (active_tab == GAME_TAB)
            hint = lang_text(TXT_HINT_GAME);
        else if (active_tab == OPTIONS_TAB)
            hint = lang_text(TXT_HINT_SETTINGS);
        else if (content_row_count < 2)
            hint = lang_text(TXT_HINT_CONTENT);
        else
            hint = lang_text(TXT_HINT_SCROLL);
    }
    draw_panel_hint(hint);
}

int read_panel_command(int open_inventory)
{
    int action = 0;
    int option_row = -1;
    focus = TAB_LIST_FOCUS;
    if (open_inventory) {
        active_tab = INVENTORY_TAB;
        focus = CONTENT_FOCUS;
    }
    reset_content_position();

    for (;;) {
        refresh_game_window(game_screen);
        int key = readchar_timeout(next_redraw_ms);
        if (key == PIXEL_TIMEOUT)
            continue;
        if (key == '\t' || key == ESCAPE)
            break;
        if (focus == TAB_LIST_FOCUS) {
            if (key == 'l') {
                focus = CONTENT_FOCUS;
                selection_started = pixel_ticks();
            } else if (key == 'k' || key == 'j') {
                active_tab = (active_tab + (key == 'k' ? TAB_COUNT - 1 : 1)) % TAB_COUNT;
                reset_content_position();
            }
        } else if (key == 'h') {
            focus = TAB_LIST_FOCUS;
        } else if (key == 'k' || key == 'j') {
            select_content_row(selected_row + (key == 'j' ? 1 : -1));
        } else if (key == '\n' || key == '\r') {
            if (active_tab == OPTIONS_TAB) {
                option_row = selected_row;
                break;
            }
            if (active_tab == GAME_TAB) {
                action = game_actions[selected_row].command;
                break;
            }
        }
    }
    focus = MAP_FOCUS;
    reset_content_position();
    if (option_row >= 0) {
        bool pending_turn = after;
        option_at(option_row);
        after = pending_turn;
    } else if (action == NEW_GAME_ACTION) {
        restart_game();
        action = 0;
    }
    refresh_game_window(game_screen);
    return action;
}
