#include <curses.h>
#include <string.h>
#include "core/rogue.h"
#include "game/ui/glyph_bitmap.h"
#include "game/ui/status_panel.h"
#include "platform/pixel_display.h"

enum {
    INVENTORY_TAB, JOURNAL_TAB, MESSAGES_TAB, CONTROLS_TAB, HELP_TAB, OPTIONS_TAB, GAME_TAB, TAB_COUNT
};
enum { NEW_GAME_ACTION = 256, LOAD_GAME_ACTION, EXIT_GAME_ACTION };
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

static const RogueText tabs[TAB_COUNT] = {
    TXT_TAB_INVENTORY, TXT_TAB_JOURNAL, TXT_TAB_MESSAGES, TXT_TAB_CONTROLS, TXT_TAB_HELP, TXT_TAB_SETTINGS, TXT_TAB_GAME
};
static const struct {
    RogueText label;
    int command;
} game_actions[] = {
    {TXT_GAME_CONTINUE, 0}, {TXT_GAME_NEW, NEW_GAME_ACTION},
    {TXT_GAME_REFRESH, CTRL('R')}, {TXT_GAME_SAVE, 'S'},
    {TXT_FRONT_LOAD, LOAD_GAME_ACTION}, {TXT_GAME_TITLE, 'Q'}, {TXT_GAME_QUIT, EXIT_GAME_ACTION}
};
static const RogueText help_topics[] = {TXT_HELP_GOAL, TXT_HELP_FIRST, TXT_HELP_FOOD_RULE};
static const struct {
    uint16_t glyph;
    RogueText label;
} help_symbols[] = {
    {0x00b7, TXT_HELP_SYMBOL_FLOOR}, {0x2501, TXT_HELP_SYMBOL_PASSAGE},
    {0x25a3, TXT_HELP_SYMBOL_DOOR}, {0x2500, TXT_HELP_SYMBOL_WALL},
    {0x265f, TXT_HELP_SYMBOL_PLAYER}, {0x9f8d, TXT_HELP_SYMBOL_MONSTER},
    {0x2697, TXT_HELP_SYMBOL_POTION}, {0x25a7, TXT_HELP_SYMBOL_SCROLL},
    {0x2668, TXT_HELP_SYMBOL_FOOD}, {0x25cf, TXT_HELP_SYMBOL_GOLD},
    {0x2694, TXT_HELP_SYMBOL_WEAPON}, {0x26e8, TXT_HELP_SYMBOL_ARMOR},
    {0x26ac, TXT_HELP_SYMBOL_RING}, {0x2695, TXT_HELP_SYMBOL_STICK},
    {0x25c6, TXT_HELP_SYMBOL_AMULET},
#ifdef ROGUE_NNIX
    {0x25a4, TXT_HELP_SYMBOL_STAIRS_NNIX}, {0x26a0, TXT_HELP_SYMBOL_TRAP_NNIX}
#else
    {0x25a4, TXT_HELP_SYMBOL_STAIRS}, {0x26a0, TXT_HELP_SYMBOL_TRAP}
#endif
};
#ifdef ROGUE_NNIX
static const RogueText controller_help[] = {
    TXT_NNIX_CONTROLS_MOVE, TXT_NNIX_CONTROLS_ATTACK, TXT_NNIX_CONTROLS_RUN,
    TXT_NNIX_CONTROLS_STAIRS, TXT_NNIX_CONTROLS_REST, TXT_NNIX_CONTROLS_PICKUP,
    TXT_NNIX_CONTROLS_SEARCH, TXT_NNIX_CONTROLS_INVENTORY, TXT_NNIX_CONTROLS_USE,
    TXT_NNIX_CONTROLS_THROW, TXT_NNIX_CONTROLS_NAME, TXT_NNIX_CONTROLS_DROP, TXT_NNIX_CONTROLS_CANCEL
};
#endif
static const RogueText hunger_names[] = {TXT_HUNGER_NORMAL, TXT_HUNGER_HUNGRY, TXT_HUNGER_WEAK, TXT_HUNGER_FAINT};
struct message_log {
    uint16_t lines[MESSAGE_LINE_CAPACITY][CONTENT_WIDTH + 1];
    int next, count;
};

static struct message_log current_messages, message_history;
static int active_tab = MESSAGES_TAB;
static enum panel_focus focus = MAP_FOCUS;
static struct panel_position {
    int selected_row, first_visible_row;
} tab_positions[TAB_COUNT] = {[MESSAGES_TAB] = {-1, 0}};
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
    tab_positions[MESSAGES_TAB].selected_row = -1;
    content_row_count = 0;
    current_messages.next = current_messages.count = 0;
    message_history.next = message_history.count = 0;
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
    if (tab == MESSAGES_TAB && (!count || position->selected_row < 0)) {
        position->selected_row = count && focus == CONTENT_FOCUS ? count - 1 : -1;
        position->first_visible_row = max(0, count - PANEL_ROWS);
        return;
    }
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

void clear_panel_messages(void)
{
    current_messages.next = current_messages.count = 0;
}

static void push_message(struct message_log *log, const uint16_t *line)
{
    uint16_t *destination = log->lines[log->next];
    for (; *line; ++line)
        *destination++ = *line;
    *destination = 0;
    log->next = (log->next + 1) % MESSAGE_LINE_CAPACITY;
    if (log->count < MESSAGE_LINE_CAPACITY)
        ++log->count;
}

static const uint16_t *message_line(const struct message_log *log, int index)
{
    int first = log->next - log->count + MESSAGE_LINE_CAPACITY;
    return log->lines[(first + index) % MESSAGE_LINE_CAPACITY];
}

static void add_message_text(struct message_log *log, const uint16_t *text)
{
    uint16_t line[CONTENT_WIDTH + 1];
    while (*text) {
        text = wrap_panel_line(text, line, CONTENT_WIDTH);
        push_message(log, line);
    }
}

void append_panel_message(const uint16_t *text)
{
    add_message_text(&current_messages, text);
}

void archive_panel_messages(const uint16_t *text)
{
    for (int i = 0; i < current_messages.count; ++i)
        push_message(&message_history, message_line(&current_messages, i));
    add_message_text(&message_history, text);
    clear_panel_messages();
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

static int message_count(const uint16_t *message)
{
    uint16_t line[CONTENT_WIDTH + 1];
    int count = current_messages.count;
    for (; *message; ++count)
        message = wrap_panel_line(message, line, CONTENT_WIDTH);
    return count;
}

static void draw_message_line(int index, int start, const uint16_t *line, int invert)
{
    if (index >= start && index < start + PANEL_ROWS)
        draw_text(DUNGEON_ROWS + index - start, CONTENT_START, CONTENT_END, line, invert);
}

static void draw_message_label(int index, int start, RogueText label, int invert)
{
    if (index < start || index >= start + PANEL_ROWS)
        return;
    const char *text = lang_text(label);
    int column = CONTENT_START;
    if (label == TXT_MESSAGES_HISTORY)
        column += max(0, CONTENT_WIDTH - (int)text_width(text)) / 2;
    draw_label(DUNGEON_ROWS + index - start, column, CONTENT_END, text, invert);
}

static int current_message_heading(void)
{
    return message_history.count + 1;
}

static void draw_messages(const uint16_t *message, int start, int current_count, int invert, bool browse)
{
    int offset = 0;
    if (browse) {
        draw_message_label(0, start, TXT_MESSAGES_HISTORY, invert);
        for (int i = 0; i < message_history.count; ++i)
            draw_message_line(i + 1, start, message_line(&message_history, i), invert);
        offset = current_message_heading();
        draw_message_label(offset++, start, TXT_MESSAGES_CURRENT, invert);
        if (!current_count)
            draw_message_label(offset, start, TXT_MESSAGES_EMPTY, invert);
    }
    for (int i = 0; i < current_messages.count; ++i)
        draw_message_line(offset + i, start, message_line(&current_messages, i), invert);

    uint16_t line[CONTENT_WIDTH + 1];
    for (int i = offset + current_messages.count; *message && i < start + PANEL_ROWS; ++i) {
        message = wrap_panel_line(message, line, CONTENT_WIDTH);
        draw_message_line(i, start, line, invert);
    }
}

static int help_rows(int index, int start, int end, RogueText label, uint16_t glyph)
{
    uint16_t text[MAXSTR], line[CONTENT_WIDTH + 1];
    const char *source = lang_text(label);
    size_t length = 0;
    while (*source && length + 1 < sizeof text / sizeof *text)
        text[length++] = decode_utf8(&source);
    text[length] = 0;

    int column = CONTENT_START + (glyph ? 3 : 0);
    int invert = focus == CONTENT_FOCUS;
    const uint16_t *remaining = text;
    bool first = true;
    while (*remaining) {
        remaining = wrap_panel_line(remaining, line, CONTENT_END - column);
        if (index >= start && index < end) {
            int row = DUNGEON_ROWS + index - start;
            if (first && glyph)
                draw_glyph(row, CONTENT_START, glyph, 2, invert);
            draw_text(row, column, CONTENT_END, line, invert);
        }
        first = false;
        ++index;
    }
    return index;
}

static int layout_help(int start, int end)
{
    int index = 0;
    for (size_t i = 0; i < sizeof help_topics / sizeof *help_topics; ++i)
        index = help_rows(index, start, end, help_topics[i], 0);
    index = help_rows(index, start, end, TXT_HELP_SYMBOLS, 0);
    for (size_t i = 0; i < sizeof help_symbols / sizeof *help_symbols; ++i)
        index = help_rows(index, start, end, help_symbols[i].label, help_symbols[i].glyph);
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
        return 1 + max(1, discovery_entry(-1, NULL, 0));
    case HELP_TAB:
        return layout_help(0, 0);
    case CONTROLS_TAB:
#ifdef ROGUE_NNIX
        return sizeof controller_help / sizeof *controller_help;
#else
        for (const struct localized_help *help = helpstr; help->h_desc; ++help)
            count += help->h_print != 0;
        return count;
#endif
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
            if (index == 0)
                format_adventure_time(text, sizeof text, adventure_turns, TRUE);
            else if (discoveries)
                discovery_entry(index - 1, text, sizeof text);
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
#ifdef ROGUE_NNIX
        for (index = start; index < end; ++index)
            draw_content_entry(index, lang_text(controller_help[index]));
#else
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
#endif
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
#ifdef ROGUE_NNIX
    snprintf(text, size, "%s", lang_text(TXT_NNIX_INVENTORY_HINT));
    const char *const shortcuts[] = {"A", "B", "C", "D"};
#else
    snprintf(text, size, "%s", lang_text(TXT_HINT_INVENTORY));
#endif
    THING *item = selected_inventory_item();
    if (!item)
        return;
    const int keys[] = {' ', INVENTORY_THROW, INVENTORY_NAME, INVENTORY_DROP};
    for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i) {
        struct inventory_action action = inventory_action_at(item, keys[i]);
        if (!action.command)
            continue;
#ifdef ROGUE_NNIX
        const char *key_label = shortcuts[i];
#else
        char key[] = {(char)keys[i], '\0'};
        const char *key_label = i ? key : "Space/Enter";
#endif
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
    int tab = focus == MAP_FOCUS && (*message || current_messages.count || hint) ? MESSAGES_TAB : active_tab;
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
        int invert = tab_focused || (selected && focus == MAP_FOCUS);
        draw_glyph(DUNGEON_ROWS + i, 0, selected ? '>' : ' ', 1, invert);
        draw_label(DUNGEON_ROWS + i, 1, TAB_SEPARATOR, lang_text(tabs[i]), invert);
    }

    next_redraw_ms = -1;
    bool browsing_messages = tab == MESSAGES_TAB && focus != MAP_FOCUS;
    int current_count = tab == MESSAGES_TAB ? message_count(message) : 0;
    content_row_count = tab == MESSAGES_TAB ? current_count : tab_entry_count(tab);
    if (browsing_messages)
        content_row_count = current_message_heading() + 1 + max(1, current_count);
    if (tab != MESSAGES_TAB || browsing_messages)
        adjust_content_position(tab, content_row_count);
    const struct panel_position *position = &tab_positions[tab];
    int start = position->first_visible_row;
    if (tab == MESSAGES_TAB) {
        int message_start = browsing_messages ? start : max(0, current_count - PANEL_ROWS);
        draw_messages(message, message_start, current_count, content_focused, browsing_messages);
    } else {
        int end = start + PANEL_ROWS;
        draw_tab_entries(start, end < content_row_count ? end : content_row_count);
    }
    if (content_focused && content_row_count)
        draw_glyph(DUNGEON_ROWS + position->selected_row - start, CONTENT_START - 1, '>', 1, TRUE);
    draw_stats();

    char shortcuts[MAXSTR];
    if (!hint) {
        if (panel_notice)
            hint = lang_text(panel_notice);
        else if (focus == MAP_FOCUS) {
#ifdef ROGUE_NNIX
            bool stairs_here = ground_symbol_at(hero.y, hero.x) == STAIRS;
            hint = lang_text(stairs_here ? (amulet ? TXT_NNIX_STAIRS_BOTH : TXT_NNIX_STAIRS_DOWN) :
                             TXT_NNIX_MAP_HINT);
#else
            hint = lang_text(TXT_HINT_MAP);
#endif
        } else if (tab_focused) {
#ifdef ROGUE_NNIX
            hint = lang_text(TXT_NNIX_TAB_HINT);
#else
            hint = lang_text(TXT_HINT_TAB_LIST);
#endif
        }
        else if (tab == INVENTORY_TAB) {
            inventory_hint(shortcuts, sizeof shortcuts);
            hint = shortcuts;
        } else if (browsing_messages) {
#ifdef ROGUE_NNIX
            hint = lang_text(position->selected_row < current_message_heading()
                             ? TXT_NNIX_MSG_HISTORY : TXT_NNIX_MSG_CURRENT);
#else
            hint = lang_text(position->selected_row < current_message_heading()
                             ? TXT_HINT_MESSAGES_HISTORY : TXT_HINT_MESSAGES_CURRENT);
#endif
        }
#ifdef ROGUE_NNIX
        else
            hint = lang_text(tab == GAME_TAB || tab == OPTIONS_TAB ? TXT_NNIX_SELECT_HINT :
                             TXT_NNIX_CONTENT_HINT);
#else
        else if (tab == GAME_TAB)
            hint = lang_text(TXT_HINT_GAME);
        else if (tab == OPTIONS_TAB)
            hint = lang_text(panel_option_editing() ? TXT_HINT_OPTION_EDITING : TXT_HINT_SETTINGS);
        else if (content_row_count < 2)
            hint = lang_text(TXT_HINT_CONTENT);
        else
            hint = lang_text(TXT_HINT_SCROLL);
#endif
    }
    draw_panel_hint(hint);
}

char read_panel_command(enum panel_entry entry, THING **selected_item)
{
    int action = 0;
    focus = TAB_LIST_FOCUS;
    if (entry != PANEL_TABS) {
        switch (entry) {
        case PANEL_INVENTORY: active_tab = INVENTORY_TAB; break;
        case PANEL_OPTIONS: active_tab = OPTIONS_TAB; break;
        case PANEL_CONTROLS: active_tab = CONTROLS_TAB; break;
        case PANEL_HELP: active_tab = HELP_TAB; break;
        default: break;
        }
        focus = CONTENT_FOCUS;
    }
    reset_selection_timer();

    for (;;) {
        refresh_game_window(game_screen);
#ifdef ROGUE_NNIX
        pixel_panel_inventory(focus == CONTENT_FOCUS && active_tab == INVENTORY_TAB);
#endif
        int key = readchar_timeout(next_redraw_ms);
#ifdef ROGUE_NNIX
        pixel_panel_inventory(FALSE);
#endif
        if (key == PIXEL_TIMEOUT)
            continue;
        panel_notice = 0;
        if (key == '\t' || key == ESCAPE)
            break;
        if (focus == TAB_LIST_FOCUS) {
            if (key == 'l') {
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
                break;
            }
        }
    }
    focus = MAP_FOCUS;
    switch (action) {
    case NEW_GAME_ACTION:
        restart_game();
        break;
    case LOAD_GAME_ACTION:
        load_game();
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
