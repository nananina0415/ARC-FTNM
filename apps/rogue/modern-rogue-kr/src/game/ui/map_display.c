#include <curses.h>
#include <string.h>
#include "core/rogue.h"
#include "game/ui/glyph_bitmap.h"
#include "game/ui/dungeon_tiles.h"
#include "game/ui/status_panel.h"
#include "platform/pixel_display.h"

enum { NORTH = 1, EAST = 2, SOUTH = 4, WEST = 8 };
enum { VIEW_COLS = NUMCOLS / 2 };

static const dungeon_tile corridor[] = {
    DUNGEON_TILE_PASSAGE_ISOLATED, DUNGEON_TILE_PASSAGE_N, DUNGEON_TILE_PASSAGE_E, DUNGEON_TILE_PASSAGE_NE,
    DUNGEON_TILE_PASSAGE_S, DUNGEON_TILE_PASSAGE_NS, DUNGEON_TILE_PASSAGE_ES, DUNGEON_TILE_PASSAGE_NES,
    DUNGEON_TILE_PASSAGE_W, DUNGEON_TILE_PASSAGE_NW, DUNGEON_TILE_PASSAGE_EW, DUNGEON_TILE_PASSAGE_NEW,
    DUNGEON_TILE_PASSAGE_SW, DUNGEON_TILE_PASSAGE_NSW, DUNGEON_TILE_PASSAGE_ESW, DUNGEON_TILE_PASSAGE_NESW
};

static int passage_neighbor(int y, int x)
{
    if (x < 0 || x >= NUMCOLS || y < 1 || y >= STATLINE)
        return 0;
    return terrain_at(y, x) == TERRAIN_PASSAGE || terrain_at(y, x) == TERRAIN_DOOR ||
           ((terrain_flags(y, x) & F_PASS) && (terrain_flags(y, x) & F_REAL));
}

static dungeon_tile wall_tile(int y, int x, int symbol)
{
    int i;
    for (i = 0; i < MAXROOMS; ++i) {
        const struct room *room = &rooms[i];
        int left = room->r_pos.x, top = room->r_pos.y;
        int right = left + room->r_max.x - 1, bottom = top + room->r_max.y - 1;
        if ((room->r_flags & (ISGONE | ISMAZE)) || x < left || x > right)
            continue;
        if (y == top || y == bottom) {
            if (x == left)
                return y == top ? DUNGEON_TILE_WALL_NW : DUNGEON_TILE_WALL_SW;
            if (x == right)
                return y == top ? DUNGEON_TILE_WALL_NE : DUNGEON_TILE_WALL_SE;
            return DUNGEON_TILE_WALL_H;
        }
    }
    if (symbol == '-')
        return DUNGEON_TILE_WALL_H;
    return DUNGEON_TILE_WALL_V;
}

dungeon_tile dungeon_tile_at(int y, int x, int symbol)
{
    switch (symbol) {
#define TILE_GLYPH(id, codepoint, color)
#define TILE_BITMAP(id, codepoint, color, ...)
#define TILE_SYMBOL(id, symbol, codepoint, color) case symbol: return DUNGEON_TILE_##id;
#include "dungeon_tiles.def"
#undef TILE_GLYPH
#undef TILE_BITMAP
#undef TILE_SYMBOL
    case '-': case '|':
        return wall_tile(y, x, symbol);
    case PASSAGE: {
        unsigned mask = 0;
        if (passage_neighbor(y - 1, x)) mask |= NORTH;
        if (passage_neighbor(y, x + 1)) mask |= EAST;
        if (passage_neighbor(y + 1, x)) mask |= SOUTH;
        if (passage_neighbor(y, x - 1)) mask |= WEST;
        return corridor[mask];
    }
    default:
        if (symbol < ' ' || symbol > '~')
            symbol = '?';
        return (dungeon_tile)(DUNGEON_TILE_ASCII_FIRST + symbol - ' ');
    }
}

static const dungeon_visual dungeon_visuals[] = {
#define TILE_GLYPH(id, codepoint, color) [DUNGEON_TILE_##id] = {codepoint, color, NULL},
#define TILE_BITMAP(id, codepoint, color, ...) [DUNGEON_TILE_##id] = {codepoint, color, (const uint16_t[GLYPH_SIZE]){__VA_ARGS__}},
#define TILE_SYMBOL(id, symbol, codepoint, color) [DUNGEON_TILE_##id] = {codepoint, color, NULL},
#include "dungeon_tiles.def"
#undef TILE_GLYPH
#undef TILE_BITMAP
#undef TILE_SYMBOL
};

dungeon_visual dungeon_tile_visual(dungeon_tile tile)
{
    if ((unsigned)tile < DUNGEON_TILE_ASCII_FIRST)
        return dungeon_visuals[tile];
    if (tile >= DUNGEON_TILE_ASCII_FIRST && tile <= DUNGEON_TILE_ASCII_LAST)
        return (dungeon_visual){.codepoint = ' ' + tile - DUNGEON_TILE_ASCII_FIRST};
    return (dungeon_visual){.codepoint = '?'};
}

WINDOW *game_screen;
static int dungeon_visible;
static uint16_t game_message[MAXSTR];
static int message_input_column;
static const char *dungeon_hint;
static uint16_t menu_text[NUMLINES][NUMCOLS];
static uint16_t result_text[NUMLINES][NUMCOLS];
enum { WIDE_GLYPH_TAIL = 0xd800 };

void clear_menu_window(void)
{
    memset(menu_text, 0, sizeof menu_text);
    wclear(hw);
}

static int write_text_at(uint16_t *line, int start, int end, const char *text)
{
    int column = start;
    while (*text) {
        uint16_t glyph = decode_utf8(&text);
        int width = text_glyph_columns(glyph);
        if (glyph < ' ' || column + width > end)
            break;
        line[column++] = glyph;
        if (width > 1)
            line[column++] = WIDE_GLYPH_TAIL;
    }
    return column;
}

int write_menu_text(int row, int start, int end, const char *text)
{
    int column = write_text_at(menu_text[row], start, end, text);
    wmove(hw, row, column < NUMCOLS ? column : NUMCOLS - 1);
    return column;
}

void clear_menu_text_from(int row, int column)
{
    memset(menu_text[row] + column, 0, (size_t)(NUMCOLS - column) * sizeof *menu_text[row]);
    wmove(hw, row, column);
    wclrtoeol(hw);
}

void write_result_text(int row, const char *text)
{
    write_result_text_at(row, 0, NUMCOLS, text);
}

void write_result_text_at(int row, int start, int end, const char *text)
{
    write_text_at(result_text[row], start, end, text);
}

void clear_game_text(void)
{
    game_message[0] = 0;
    message_input_column = 0;
    dungeon_hint = NULL;
    memset(result_text, 0, sizeof result_text);
}

void dismiss_game_prompt(void)
{
    game_message[0] = 0;
    message_input_column = 0;
    mpos = 0;
    wmove(game_screen, 0, 0);
    wclrtoeol(game_screen);
}

void archive_game_messages(void)
{
    append_panel_message(game_message);
    dismiss_game_prompt();
}

int set_game_message(const char *text)
{
    if (!*text) {
        if (game_message[0] || mpos)
            dismiss_game_prompt();
        return 0;
    } else if (dungeon_visible) {
        /* 입력을 받은 프롬프트는 mpos가 0이므로 새 메시지로 교체한다. */
        if (mpos)
            append_panel_message(game_message);
    }

    size_t length = 0;
    while (*text && length + 1 < sizeof game_message / sizeof *game_message) {
        uint16_t glyph = decode_utf8(&text);
        game_message[length++] = glyph >= ' ' || glyph == '\n' ? glyph : ' ';
    }
    while (length && game_message[length - 1] == '\n')
        --length;
    game_message[length] = 0;
    if (dungeon_visible && length)
        select_message_tab();

    int columns = 0;
    while (length && game_message[length - 1] != '\n')
        columns += text_glyph_columns(game_message[--length]);
    message_input_column = columns < NUMCOLS ? columns : NUMCOLS - 1;
    /* 프롬프트 뒤의 파일 이름과 확인 키는 ASCII 창의 같은 열에 표시한다. */
    wmove(game_screen, 0, 0);
    wclrtoeol(game_screen);
    wmove(game_screen, 0, message_input_column);
    return message_input_column;
}

void set_dungeon_hint(const char *text)
{
    dungeon_hint = text;
}

static int draw_text_line(const uint16_t *line, int row)
{
    int columns = 0;
    for (; *line && *line != '\n'; ++line) {
        int width = text_glyph_columns(*line);
        if (columns + width > NUMCOLS)
            break;
        pixel_glyph(columns * ASCII_GLYPH_WIDTH, row * GLYPH_SIZE,
                    *line, width * ASCII_GLYPH_WIDTH, FALSE);
        columns += width;
    }
    return columns;
}

static void draw_dungeon_panel(void)
{
    uint16_t message[MAXSTR + NUMCOLS];
    size_t length = 0;
    while (game_message[length]) {
        message[length] = game_message[length];
        ++length;
    }

    int y, x;
    getyx(game_screen, y, x);
    size_t text_end = length;
    for (int column = message_input_column; column < NUMCOLS; ++column) {
        unsigned ch = mvwinch(game_screen, 0, column) & A_CHARTEXT;
        message[length++] = ch >= ' ' && ch <= '~' ? ch : ' ';
    }
    wmove(game_screen, y, x);
    while (length > text_end && message[length - 1] == ' ')
        --length;
    message[length] = 0;
    draw_status_panel(message, dungeon_hint);
}

void init_game_screen(void)
{
    static bool curses_started;
    if (!curses_started) {
        initscr();
        curses_started = TRUE;
    } else if (isendwin()) {
        refresh();
    }
    curs_set(0);
    game_screen = newpad(NUMLINES, NUMCOLS);
    hw = newpad(NUMLINES, NUMCOLS);
    if (!game_screen || !hw) {
        endwin();
        fputs(lang_text(TXT_DUNGEON_ALLOCATION_ERROR), stderr);
        exit(EXIT_FAILURE);
    }
}

void close_game_screen(void)
{
    if (game_screen) {
        delwin(hw);
        delwin(game_screen);
        hw = game_screen = NULL;
        endwin();
        resetltchars();
    }
    reset_game_messages();
    reset_status_panel();
    memset(menu_text, 0, sizeof menu_text);
    set_dungeon_visible(FALSE);
}

void set_dungeon_visible(int visible)
{
    dungeon_visible = visible;
    if (!visible)
        clear_game_text();
}

#if ROGUE_COLOR
bool dungeon_colors = TRUE;

#endif

static void draw_window(WINDOW *source, int dungeon, int start, int overlay, int row_limit)
{
    int cy, cx, rows, cols;
    getyx(source, cy, cx);
    getmaxyx(source, rows, cols);
    int left = hero.x - VIEW_COLS / 2;
    if (left < 0) left = 0;
    if (left > NUMCOLS - VIEW_COLS) left = NUMCOLS - VIEW_COLS;
    pixel_begin(VIEW_COLS * GLYPH_SIZE, DISPLAY_ROWS * GLYPH_SIZE);
    if (!overlay)
        pixel_clear();
    int first_row = dungeon ? 1 : 0;
    int last_row = dungeon ? STATLINE : rows;
    if (last_row > row_limit)
        last_row = row_limit;
    for (int y = first_row; y < last_row; ++y) {
        int display_row = dungeon ? y - first_row : y;
        int first = dungeon ? left : 0;
        if (!dungeon && source == game_screen && y == 0)
            first = draw_text_line(game_message, display_row);
        int end = dungeon ? left + VIEW_COLS : cols;
        for (int x = first; x < end; ++x) {
            uint16_t text = 0;
            if (!dungeon && source == game_screen)
                text = result_text[y][x];
            else if (!dungeon && (source == hw || (overlay && x > 0)))
                text = menu_text[y][x - (overlay ? 1 : 0)];
            if (text) {
                if (text != WIDE_GLYPH_TAIL)
                    pixel_glyph((start + x) * ASCII_GLYPH_WIDTH, display_row * GLYPH_SIZE,
                                text, text_glyph_columns(text) * ASCII_GLYPH_WIDTH, FALSE);
                continue;
            }
            chtype cell = mvwinch(source, y, x);
            int symbol = cell & A_CHARTEXT;
            int invert = (cell & (A_STANDOUT | A_REVERSE)) != 0;
            if (dungeon) {
                dungeon_tile tile = dungeon_tile_at(y, x, symbol);
                dungeon_visual visual = dungeon_tile_visual(tile);
                bool is_player = tile == DUNGEON_TILE_PLAYER && y == hero.y && x == hero.x;
                if (is_player)
                    invert = FALSE;
                uint32_t color = 0;
#if ROGUE_COLOR
                if (dungeon_colors && (tile != DUNGEON_TILE_PLAYER || is_player))
                    color = visual.color;
#endif
                pixel_tile((x - left) * GLYPH_SIZE, display_row * GLYPH_SIZE, &visual, invert, color);
            } else {
                pixel_glyph((start + x) * ASCII_GLYPH_WIDTH, display_row * GLYPH_SIZE,
                            (uint16_t)symbol, ASCII_GLYPH_WIDTH, invert);
            }
        }
    }
    if (dungeon)
        draw_dungeon_panel();
    else if (overlay)
        draw_panel_hint(lang_text(TXT_HINT_CONTINUE_SPACE));
    wmove(source, cy, cx);
}

int refresh_dungeon(WINDOW *source)
{
    draw_window(source, TRUE, 0, FALSE, NUMLINES);
    pixel_present();
    return OK;
}

int refresh_game_window(WINDOW *win)
{
    draw_window(win, dungeon_visible && win == game_screen, 0, FALSE, NUMLINES);
    pixel_present();
    return OK;
}

void draw_map_result(void)
{
    draw_window(game_screen, FALSE, 0, FALSE, DUNGEON_ROWS);
}

void refresh_inventory_overlay(WINDOW *win)
{
    draw_window(win, FALSE, NUMCOLS - getmaxx(win), TRUE, NUMLINES);
    pixel_present();
}

int dungeon_input(int timeout_ms)
{
    int key = pixel_read_key(timeout_ms);
    if (key == PIXEL_CLOSE)
        leave(0);
    return key;
}
