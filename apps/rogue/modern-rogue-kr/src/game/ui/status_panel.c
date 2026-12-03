#include <curses.h>
#include <string.h>
#include "core/rogue.h"
#include "core/save_slot.h"
#include "game/ui/glyph_bitmap.h"
#include "game/ui/status_panel.h"
#include "platform/pixel_display.h"

enum {
    INVENTORY_TAB, JOURNAL_TAB, MESSAGES_TAB, CONTROLS_TAB, HELP_TAB, OPTIONS_TAB, GAME_TAB, TAB_COUNT
};
enum { NEW_GAME_ACTION = 256, EXIT_GAME_ACTION };
enum panel_focus {
    MAP_FOCUS, TAB_LIST_FOCUS, CONTENT_FOCUS
};
enum {
    TAB_SEPARATOR = 10, STATUS_SEPARATOR = NUMCOLS - 25,
    CONTENT_START = TAB_SEPARATOR + 2, CONTENT_END = STATUS_SEPARATOR - 1,
    CONTENT_WIDTH = CONTENT_END - CONTENT_START,
    MESSAGE_HISTORY_ROWS = PANEL_ROWS - 1,
    MARQUEE_START_MS = 600, MARQUEE_STEP_MS = 140, MARQUEE_END_MS = 850
};

static const RogueText tabs[TAB_COUNT] = {
    TXT_TAB_INVENTORY, TXT_TAB_JOURNAL, TXT_TAB_MESSAGES, TXT_TAB_CONTROLS, TXT_TAB_HELP, TXT_TAB_SETTINGS, TXT_TAB_GAME
};
static const struct {
    RogueText label;
    int command;
} game_actions[] = {
    {TXT_GAME_CONTINUE, 0}, {TXT_GAME_NEW, NEW_GAME_ACTION},
    {TXT_GAME_REFRESH, CTRL('R')}, {TXT_GAME_SAVE, 'S'},
    {TXT_GAME_TITLE, 'Q'}, {TXT_GAME_QUIT, EXIT_GAME_ACTION}
};
static const RogueText help_topics[] = {
    TXT_HELP_SEARCH_RULE, TXT_HELP_TRAP_RULE, TXT_HELP_STAIRS_RULE,
    TXT_HELP_DISGUISE_RULE, TXT_HELP_REST_RULE,
    TXT_HELP_IDENTIFICATION_RULE, TXT_HELP_CURSE_RULE
};
static const struct {
    dungeon_tile tile;
    RogueText label;
} help_symbols[] = {
    {DUNGEON_TILE_FLOOR, TXT_HELP_SYMBOL_FLOOR}, {DUNGEON_TILE_PASSAGE_EW, TXT_HELP_SYMBOL_PASSAGE},
    {DUNGEON_TILE_DOOR, TXT_HELP_SYMBOL_DOOR}, {DUNGEON_TILE_WALL_H, TXT_HELP_SYMBOL_WALL},
    {DUNGEON_TILE_PLAYER, TXT_HELP_SYMBOL_PLAYER}, {DUNGEON_TILE_DRAGON, TXT_HELP_SYMBOL_MONSTER},
    {DUNGEON_TILE_POTION, TXT_HELP_SYMBOL_POTION}, {DUNGEON_TILE_SCROLL, TXT_HELP_SYMBOL_SCROLL},
    {DUNGEON_TILE_FOOD, TXT_HELP_SYMBOL_FOOD}, {DUNGEON_TILE_GOLD, TXT_HELP_SYMBOL_GOLD},
    {DUNGEON_TILE_WEAPON, TXT_HELP_SYMBOL_WEAPON}, {DUNGEON_TILE_ARMOR, TXT_HELP_SYMBOL_ARMOR},
    {DUNGEON_TILE_RING, TXT_HELP_SYMBOL_RING}, {DUNGEON_TILE_STICK, TXT_HELP_SYMBOL_STICK},
    {DUNGEON_TILE_AMULET, TXT_HELP_SYMBOL_AMULET},
    {DUNGEON_TILE_STAIRS, TXT_HELP_SYMBOL_STAIRS}, {DUNGEON_TILE_TRAP, TXT_HELP_SYMBOL_TRAP}
};
static const RogueText hunger_names[] = {TXT_HUNGER_NORMAL, TXT_HUNGER_HUNGRY, TXT_HUNGER_WEAK, TXT_HUNGER_FAINT};
static struct {
    uint16_t lines[MESSAGE_HISTORY_ROWS][CONTENT_WIDTH + 1];
    int count;
} message_history;
static int active_tab = MESSAGES_TAB;
static enum panel_focus focus = MAP_FOCUS;
static struct panel_position {
    int selected_row, first_visible_row;
} tab_positions[TAB_COUNT];
static int content_row_count;
static uint64_t selection_started;
static int next_redraw_ms;
static RogueText panel_notice;

static void reset_selection_timer(void)
{
    selection_started = pixel_ticks();
}

void reset_status_panel(void)
{
    active_tab = MESSAGES_TAB;
    focus = MAP_FOCUS;
    memset(tab_positions, 0, sizeof tab_positions);
    content_row_count = 0;
    message_history.count = 0;
    next_redraw_ms = -1;
    panel_notice = 0;
    reset_selection_timer();
}

static void keep_selection_visible(struct panel_position *position, int count)
{
    int last_page = max(0, count - PANEL_ROWS);
    if (position->first_visible_row > last_page)
        position->first_visible_row = last_page;
    if (position->selected_row < position->first_visible_row)
        position->first_visible_row = position->selected_row;
    else if (position->selected_row >= position->first_visible_row + PANEL_ROWS)
        position->first_visible_row = position->selected_row - PANEL_ROWS + 1;
}

static void adjust_content_position(int tab, int count)
{
    struct panel_position *position = &tab_positions[tab];
    if (position->selected_row >= count)
        position->selected_row = max(0, count - 1);
    keep_selection_visible(position, count);
}

static void move_content_selection(int step)
{
    if (!content_row_count)
        return;
    struct panel_position *position = &tab_positions[active_tab];
    int row = position->selected_row + step;
    position->selected_row = (row + content_row_count) % content_row_count;
    keep_selection_visible(position, content_row_count);
    reset_selection_timer();
}

static const uint16_t *wrap_panel_line(const uint16_t *text, uint16_t *line, int columns)
{
    int length = 0, last_space = 0;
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

void select_message_tab(void)
{
    if (focus == MAP_FOCUS)
        active_tab = MESSAGES_TAB;
}

void append_panel_message(const uint16_t *text)
{
    if (!*text)
        return;

    uint16_t lines[MESSAGE_HISTORY_ROWS][CONTENT_WIDTH + 1] = {0};
    int added = 0;
    while (*text && added < MESSAGE_HISTORY_ROWS) {
        text = wrap_panel_line(text, lines[added], CONTENT_WIDTH);
        ++added;
    }
    int available = MESSAGE_HISTORY_ROWS - added;
    int retained = message_history.count < available ? message_history.count : available;
    memmove(message_history.lines + added, message_history.lines, retained * sizeof *lines);
    memcpy(message_history.lines, lines, added * sizeof *lines);
    message_history.count = added + retained;
}

static void draw_glyph(int row, int column, uint16_t glyph, int width, int invert)
{
    pixel_glyph(column * ASCII_GLYPH_WIDTH, row * GLYPH_SIZE,
                glyph, width * ASCII_GLYPH_WIDTH, invert);
}

static void draw_text_with_color(int row, int start, int end, const uint16_t *text, int invert, uint32_t color)
{
    int column = start;
    while (*text) {
        int width = text_glyph_columns(*text);
        if (column + width > end)
            break;
        pixel_colored_glyph(column * ASCII_GLYPH_WIDTH, row * GLYPH_SIZE,
                            *text++, width * ASCII_GLYPH_WIDTH, invert, color);
        column += width;
    }
    if (invert)
        while (column < end)
            draw_glyph(row, column++, ' ', 1, TRUE);
}

static void draw_text(int row, int start, int end, const uint16_t *text, int invert)
{
    draw_text_with_color(row, start, end, text, invert, 0);
}

static void draw_label(int row, int start, int end, const char *text, int invert)
{
    uint16_t line[NUMCOLS + 1];
    decode_text_line(line, text, end - start);
    draw_text(row, start, end, line, invert);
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
    const struct panel_position *position = &tab_positions[active_tab];
    int row = DUNGEON_ROWS + index - position->first_visible_row;
    int focused = focus == CONTENT_FOCUS;
    if (focused && index == position->selected_row && !panel_option_editing()) {
        uint16_t line[MAXSTR];
        int width = decode_text_line(line, text, MAXSTR - 1);
        draw_text(row, CONTENT_START, CONTENT_END, scroll_selected_text(line, width), TRUE);
    } else {
        draw_label(row, CONTENT_START, CONTENT_END, text, focused);
    }
}

enum { JOURNAL_SUMMARY, JOURNAL_DISCOVERY_HEADER, JOURNAL_FIRST_DISCOVERY };

static void draw_journal_summary(void)
{
    char date[MAXSTR];
    format_adventure_time(date, sizeof date, adventure_turns, TRUE);
    int slot = current_save_slot();
    bool focused = focus == CONTENT_FOCUS;
    int date_end = CONTENT_END;
    if (slot != SAVE_SLOT_NONE) {
        char saved[64];
        snprintf(saved, sizeof saved, lang_text(TXT_SLOT_SAVED), slot + 1);
        date_end -= (int)text_width(saved);
        draw_label(DUNGEON_ROWS, date_end, CONTENT_END, saved, focused);
    }
    draw_label(DUNGEON_ROWS, CONTENT_START, date_end, date, focused);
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
    enum { STAT_TEXT_BYTES = 3 * (NUMCOLS - STATUS_SEPARATOR),
           STAT_COLUMN = STATUS_SEPARATOR + 2, HEALTH_ROW = 3 };
    char stats[PANEL_ROWS][STAT_TEXT_BYTES];
    char weapon[STAT_TEXT_BYTES];
    if (cur_weapon)
        format_inventory_name(cur_weapon, weapon, sizeof weapon, FALSE);
    snprintf(stats[0], sizeof stats[0], lang_text(TXT_STATS_FLOOR), level);
    snprintf(stats[1], sizeof stats[1], lang_text(TXT_STATS_GOLD), purse);
    snprintf(stats[2], sizeof stats[2], lang_text(TXT_STATS_XP_LEVEL), pstats.s_exp, pstats.s_lvl);
    snprintf(stats[HEALTH_ROW], sizeof stats[HEALTH_ROW], lang_text(TXT_STATS_HEALTH), pstats.s_hpt, max_hp);
    snprintf(stats[4], sizeof stats[4], lang_text(TXT_STATS_STRENGTH), pstats.s_str, max_stats.s_str);
    snprintf(stats[5], sizeof stats[5], lang_text(TXT_STATS_DEFENSE), player_defense());
    snprintf(stats[6], sizeof stats[6], lang_text(TXT_STATS_WEAPON),
             cur_weapon ? weapon : lang_text(TXT_LABEL_NONE));

    // 체력이 최대의 절반 이하이면 노랑, 4분의 1 이하이면 빨강(허기 표시와 같은 색)
    uint32_t health_color = 0;
#if ROGUE_COLOR
    if (dungeon_colors && max_hp > 0) {
        if (pstats.s_hpt * 4 <= max_hp)
            health_color = 0xff657b;
        else if (pstats.s_hpt * 2 <= max_hp)
            health_color = 0xffdf57;
    }
#endif
    for (int i = 0; i < PANEL_ROWS; ++i) {
        if (i == HEALTH_ROW) {
            uint16_t line[NUMCOLS + 1];
            decode_text_line(line, stats[i], NUMCOLS - STAT_COLUMN);
            draw_text_with_color(DUNGEON_ROWS + i, STAT_COLUMN, NUMCOLS, line, FALSE, health_color);
        } else {
            draw_label(DUNGEON_ROWS + i, STAT_COLUMN, NUMCOLS, stats[i], FALSE);
        }
    }

    if (hungry_state) {
        char hunger[STAT_TEXT_BYTES];
        snprintf(hunger, sizeof hunger, lang_text(TXT_STATS_HUNGER), lang_text(hunger_names[hungry_state]));
        int column = STAT_COLUMN + (int)text_width(stats[HEALTH_ROW]);
        uint16_t line[NUMCOLS + 1];
        decode_text_line(line, hunger, NUMCOLS - column);
        uint32_t color = 0;
#if ROGUE_COLOR
        static const uint32_t hunger_colors[] = {0, 0xffdf57, 0xff9d4d, 0xff657b};
        if (dungeon_colors)
            color = hunger_colors[hungry_state];
#endif
        draw_text_with_color(DUNGEON_ROWS + HEALTH_ROW, column, NUMCOLS, line, FALSE, color);
    }
}

static void draw_current_message(const uint16_t *message)
{
    uint16_t line[CONTENT_WIDTH + 1];
    for (int row = DUNGEON_ROWS; *message && row < HINT_ROW; ++row) {
        message = wrap_panel_line(message, line, CONTENT_WIDTH);
        draw_text(row, CONTENT_START, CONTENT_END, line, FALSE);
    }
}

static void draw_message_history(void)
{
    const char *heading = lang_text(TXT_MESSAGES_HISTORY);
    int column = CONTENT_START + max(0, CONTENT_WIDTH - (int)text_width(heading)) / 2;
    draw_label(DUNGEON_ROWS, column, CONTENT_END, heading, FALSE);
    for (int i = 0; i < message_history.count; ++i)
        draw_text(DUNGEON_ROWS + 1 + i, CONTENT_START, CONTENT_END, message_history.lines[i], FALSE);
}

static int help_rows(int index, int start, int end, RogueText label, const dungeon_visual *visual, bool bullet)
{
    uint16_t text[MAXSTR], line[CONTENT_WIDTH + 1];
    const char *source = lang_text(label);
    size_t length = 0;
    while (*source && length + 1 < sizeof text / sizeof *text)
        text[length++] = decode_utf8(&source);
    text[length] = 0;

    int column = CONTENT_START + (visual ? GLYPH_SIZE / ASCII_GLYPH_WIDTH + 1 : bullet ? 2 : 0);
    int invert = focus == CONTENT_FOCUS;
    const uint16_t *remaining = text;
    bool first = true;
    while (*remaining) {
        remaining = wrap_panel_line(remaining, line, CONTENT_END - column);
        if (index >= start && index < end) {
            int row = DUNGEON_ROWS + index - start;
            if (first && visual)
                pixel_tile(CONTENT_START * ASCII_GLYPH_WIDTH, row * GLYPH_SIZE, visual, invert, 0);
            else if (first && bullet)
                draw_glyph(row, CONTENT_START, '-', 1, invert);
            draw_text(row, column, CONTENT_END, line, invert);
        }
        first = false;
        ++index;
    }
    return index;
}

static int layout_help(int start, int end)
{
    int index = help_rows(0, start, end, TXT_HELP_GOAL, NULL, FALSE);
    for (size_t i = 0; i < sizeof help_topics / sizeof *help_topics; ++i)
        index = help_rows(index, start, end, help_topics[i], NULL, TRUE);
    index = help_rows(index + 1, start, end, TXT_HELP_SYMBOLS, NULL, FALSE);
    for (size_t i = 0; i < sizeof help_symbols / sizeof *help_symbols; ++i) {
        dungeon_visual visual = dungeon_tile_visual(help_symbols[i].tile);
        index = help_rows(index, start, end, help_symbols[i].label, &visual, FALSE);
    }
    return index;
}

static int tab_entry_count(int tab)
{
    int count = 0;
    switch (tab) {
    case INVENTORY_TAB:
        for (THING *item = pack; item; item = next(item))
            ++count;
        return count;
    case JOURNAL_TAB:
        return JOURNAL_FIRST_DISCOVERY + max(1, discovery_entry(-1, NULL, 0));
    case HELP_TAB:
        return layout_help(0, 0);
    case CONTROLS_TAB:
        for (const struct localized_help *help = helpstr; help->h_desc; ++help)
            count += help->h_print != 0;
        return count;
    case OPTIONS_TAB:
        return panel_option_count();
    case GAME_TAB:
        return sizeof game_actions / sizeof *game_actions;
    default:
        return 0;
    }
}

static void draw_tab_entries(int start, int end)
{
    char text[MAXSTR];
    int index = 0;
    switch (active_tab) {
    case INVENTORY_TAB:
        for (THING *item = pack; item && index < end; item = next(item), ++index) {
            if (index < start)
                continue;
            char name[MAXSTR];
            format_inventory_name(item, name, sizeof name, TRUE);
            snprintf(text, sizeof text, "%c) %s", item->o_packch, name);
            draw_content_entry(index, text);
        }
        if (!pack)
            draw_label(DUNGEON_ROWS, CONTENT_START, CONTENT_END,
                       lang_text(TXT_INVENTORY_EMPTY), focus == CONTENT_FOCUS);
        break;
    case JOURNAL_TAB: {
        int discoveries = discovery_entry(-1, NULL, 0);
        for (index = start; index < end; ++index) {
            if (index == JOURNAL_SUMMARY) {
                draw_journal_summary();
                continue;
            }
            if (index == JOURNAL_DISCOVERY_HEADER)
                snprintf(text, sizeof text, "%s", lang_text(TXT_JOURNAL_DISCOVERIES));
            else if (discoveries)
                discovery_entry(index - JOURNAL_FIRST_DISCOVERY, text, sizeof text);
            else
                snprintf(text, sizeof text, "%s", lang_text(TXT_DISCOVERY_NONE));
            draw_content_entry(index, text);
        }
        break;
    }
    case HELP_TAB:
        layout_help(start, end);
        break;
    case CONTROLS_TAB:
        for (const struct localized_help *help = helpstr; help->h_desc && index < end; ++help) {
            if (!help->h_print)
                continue;
            if (index >= start) {
                const char *shortcut = help->h_ch ? unctrl(help->h_ch) : "";
                if (help->h_ch && strchr("qerzwWTPRtcd", help->h_ch))
                    snprintf(text, sizeof text, "%-4s%s (%s)", shortcut, lang_text(help->h_desc),
                             lang_text(TXT_CONTROLS_INVENTORY));
                else
                    snprintf(text, sizeof text, "%-4s%s", shortcut, lang_text(help->h_desc));
                draw_content_entry(index, text);
            }
            ++index;
        }
        break;
    case OPTIONS_TAB:
        for (index = start; index < end; ++index) {
            panel_option_summary(index, text, sizeof text, CONTENT_WIDTH);
            draw_content_entry(index, text);
        }
        break;
    case GAME_TAB:
        for (index = start; index < end; ++index)
            draw_content_entry(index, lang_text(game_actions[index].label));
        break;
    }
}

static THING *selected_inventory_item(void)
{
    THING *item = pack;
    int row = tab_positions[INVENTORY_TAB].selected_row;
    while (item && row-- > 0)
        item = next(item);
    return item;
}

struct inventory_action {
    char command;
    RogueText label;
};

static struct inventory_action primary_inventory_action(const THING *item)
{
    if (item == cur_weapon)
        return (struct inventory_action){'w', TXT_ACTION_UNEQUIP};
    if (item == cur_armor)
        return (struct inventory_action){'T', TXT_ACTION_UNEQUIP};
    if (item == cur_ring[LEFT] || item == cur_ring[RIGHT])
        return (struct inventory_action){'R', TXT_ACTION_UNEQUIP};

    switch (item->o_type) {
    case POTION: return (struct inventory_action){'q', TXT_ACTION_DRINK};
    case FOOD: return (struct inventory_action){'e', TXT_ACTION_EAT};
    case SCROLL: return (struct inventory_action){'r', TXT_ACTION_READ};
    case STICK: return (struct inventory_action){'z', TXT_ACTION_ZAP};
    case WEAPON: return (struct inventory_action){'w', TXT_ACTION_EQUIP};
    case ARMOR:
        if (!cur_armor)
            return (struct inventory_action){'W', TXT_ACTION_EQUIP};
        break;
    case RING:
        if (!cur_ring[LEFT] || !cur_ring[RIGHT])
            return (struct inventory_action){'P', TXT_ACTION_EQUIP};
        break;
    }
    return (struct inventory_action){0};
}

enum { INVENTORY_THROW = 't', INVENTORY_NAME = 'c', INVENTORY_DROP = 'd' };

static struct inventory_action inventory_action_at(const THING *item, int key)
{
    switch (key) {
    case ' ': case '\n': case '\r': return primary_inventory_action(item);
    case INVENTORY_THROW: return (struct inventory_action){INVENTORY_THROW, TXT_ACTION_THROW};
    case INVENTORY_NAME:
        if (can_name_item(item))
            return (struct inventory_action){INVENTORY_NAME, TXT_ACTION_NAME};
        break;
    case INVENTORY_DROP: return (struct inventory_action){INVENTORY_DROP, TXT_ACTION_DROP};
    }
    return (struct inventory_action){0};
}

static void inventory_hint(char *text, size_t size)
{
    snprintf(text, size, "%s", lang_text(TXT_HINT_INVENTORY));
    THING *item = selected_inventory_item();
    if (!item)
        return;
    const int keys[] = {' ', INVENTORY_THROW, INVENTORY_NAME, INVENTORY_DROP};
    for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i) {
        struct inventory_action action = inventory_action_at(item, keys[i]);
        if (!action.command)
            continue;
        char key[] = {(char)keys[i], '\0'};
        const char *key_label = i ? key : "Space/Enter";
        size_t used = strlen(text);
        snprintf(text + used, size - used, "  %s %s", key_label, lang_text(action.label));
    }
}

void draw_panel_hint(const char *hint)
{
    for (int column = 0; column < NUMCOLS; ++column)
        draw_glyph(HINT_ROW, column, ' ', 1, FALSE);
    draw_label(HINT_ROW, 0, NUMCOLS, hint, FALSE);
}

void draw_status_panel(const uint16_t *message, const char *hint)
{
    int tab = focus == MAP_FOCUS && hint ? MESSAGES_TAB : active_tab;
    int tab_focused = focus == TAB_LIST_FOCUS;
    int content_focused = focus == CONTENT_FOCUS;
    for (int i = 0; i < PANEL_ROWS; ++i) {
        int row = DUNGEON_ROWS + i;
        if (tab_focused)
            draw_text(row, 0, TAB_SEPARATOR, (const uint16_t[]){0}, TRUE);
        if (content_focused)
            draw_text(row, TAB_SEPARATOR + 1, STATUS_SEPARATOR, (const uint16_t[]){0}, TRUE);
        draw_glyph(row, TAB_SEPARATOR, '|', 1, FALSE);
        draw_glyph(row, STATUS_SEPARATOR, '|', 1, FALSE);
    }
    for (int i = 0; i < TAB_COUNT; ++i) {
        int selected = i == tab;
        draw_glyph(DUNGEON_ROWS + i, 0, selected ? '>' : ' ', 1, tab_focused);
        draw_label(DUNGEON_ROWS + i, 1, TAB_SEPARATOR, lang_text(tabs[i]), tab_focused);
    }

    next_redraw_ms = -1;
    content_row_count = tab_entry_count(tab);
    if (tab == MESSAGES_TAB) {
        if (tab_focused)
            draw_message_history();
        else
            draw_current_message(message);
    } else {
        adjust_content_position(tab, content_row_count);
        const struct panel_position *position = &tab_positions[tab];
        int start = position->first_visible_row;
        int end = start + PANEL_ROWS;
        draw_tab_entries(start, end < content_row_count ? end : content_row_count);
        if (content_focused && content_row_count)
            draw_glyph(DUNGEON_ROWS + position->selected_row - start, CONTENT_START - 1, '>', 1, TRUE);
    }
    draw_stats();

    char shortcuts[MAXSTR];
    if (!hint) {
        if (panel_notice)
            hint = lang_text(panel_notice);
        else if (focus == MAP_FOCUS) {
            hint = lang_text(TXT_HINT_MAP);
        } else if (tab_focused) {
            hint = lang_text(tab == MESSAGES_TAB ? TXT_HINT_MESSAGES_TABS : TXT_HINT_TAB_LIST);
        }
        else if (tab == INVENTORY_TAB) {
            inventory_hint(shortcuts, sizeof shortcuts);
            hint = shortcuts;
        }
        else if (tab == GAME_TAB)
            hint = lang_text(TXT_HINT_GAME);
        else if (tab == OPTIONS_TAB)
            hint = lang_text(panel_option_editing() ? TXT_HINT_OPTION_EDITING : TXT_HINT_SETTINGS);
        else if (content_row_count < 2)
            hint = lang_text(TXT_HINT_CONTENT);
        else
            hint = lang_text(TXT_HINT_SCROLL);
    }
    draw_panel_hint(hint);
}

char read_panel_command(enum panel_entry entry, THING **selected_item)
{
    int action = 0;
    focus = TAB_LIST_FOCUS;
    if (entry != PANEL_TABS) {
        switch (entry) {
        case PANEL_INVENTORY_TABS: case PANEL_INVENTORY: active_tab = INVENTORY_TAB; break;
        case PANEL_MESSAGES_TABS: active_tab = MESSAGES_TAB; break;
        case PANEL_OPTIONS: active_tab = OPTIONS_TAB; break;
        case PANEL_CONTROLS: active_tab = CONTROLS_TAB; break;
        case PANEL_HELP: active_tab = HELP_TAB; break;
        default: break;
        }
        if (entry != PANEL_INVENTORY_TABS && entry != PANEL_MESSAGES_TABS)
            focus = CONTENT_FOCUS;
    }
    reset_selection_timer();

    for (;;) {
        refresh_game_window(game_screen);
        int key = readchar_timeout(next_redraw_ms);
        if (key == PIXEL_TIMEOUT)
            continue;
        panel_notice = 0;
        if (key == '\t' || key == ESCAPE)
            break;
        if (focus == TAB_LIST_FOCUS) {
            if (key == 'l' && active_tab != MESSAGES_TAB) {
                focus = CONTENT_FOCUS;
                reset_selection_timer();
            } else if (key == 'k' || key == 'j') {
                active_tab = (active_tab + (key == 'k' ? TAB_COUNT - 1 : 1)) % TAB_COUNT;
                reset_selection_timer();
            }
        } else if (key == 'h') {
            focus = TAB_LIST_FOCUS;
        } else if (key == 'k' || key == 'j') {
            move_content_selection(key == 'j' ? 1 : -1);
        } else if (active_tab == INVENTORY_TAB) {
            THING *item = selected_inventory_item();
            if (item && (action = inventory_action_at(item, key).command)) {
                *selected_item = item;
                break;
            }
        } else if (key == ' ' || key == '\n' || key == '\r') {
            int row = tab_positions[active_tab].selected_row;
            if (active_tab == OPTIONS_TAB) {
                bool pending_turn = after;
                enum panel_option_result result = edit_panel_option(row);
                after = pending_turn;
                if (result == PANEL_OPTION_LEAVE)
                    break;
                if (result == PANEL_OPTION_FAILED)
                    panel_notice = TXT_LANGUAGE_SAVE_FAILED;
                reset_selection_timer();
            } else if (active_tab == GAME_TAB && key != ' ') {
                action = game_actions[row].command;
                if (action == 'S') {
                    archive_game_messages();
                    save_game();
                    archive_game_messages();
                    active_tab = MESSAGES_TAB;
                } else if (action == CTRL('R')) {
                    clearok(curscr, TRUE);
                } else {
                    break;
                }
                action = 0;
                focus = TAB_LIST_FOCUS;
                reset_selection_timer();
            }
        }
    }
    focus = MAP_FOCUS;
    switch (action) {
    case NEW_GAME_ACTION:
        restart_game();
        break;
    case EXIT_GAME_ACTION:
        exit_game();
        break;
    }
    if (action >= NEW_GAME_ACTION)
        action = 0;
    refresh_game_window(game_screen);
    return (char)action;
}
