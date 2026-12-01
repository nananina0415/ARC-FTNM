#include <curses.h>
#include "core/rogue.h"
#include "game/ui/glyph_bitmap.h"
#include "platform/pixel_display.h"

enum { NORTH = 1, EAST = 2, SOUTH = 4, WEST = 8 };
enum { VIEW_COLS = NUMCOLS / 2, TEXT_WIDTH = GLYPH_SIZE / 2 };
#ifdef _WIN32
enum { DISPLAY_ROWS = 30, MAP_TOP = 0, MESSAGE_ROW = STATLINE - 1, STATUS_ROW = MESSAGE_ROW + 1 };
#else
enum { DISPLAY_ROWS = NUMLINES, MAP_TOP = 1, MESSAGE_ROW = 0, STATUS_ROW = STATLINE };
#endif

static const uint16_t corridor[16] = {
    u'▪', u'╹', u'╺', u'┗', u'╻', u'┃', u'┏', u'┣',
    u'╸', u'┛', u'━', u'┻', u'┓', u'┫', u'┳', u'╋'
};

static int passage_neighbor(int y, int x)
{
    if (x < 0 || x >= NUMCOLS || y < 1 || y >= STATLINE)
        return 0;
    return terrain_at(y, x) == TERRAIN_PASSAGE || terrain_at(y, x) == TERRAIN_DOOR ||
           ((terrain_flags(y, x) & F_PASS) && (terrain_flags(y, x) & F_REAL));
}

static uint16_t wall_glyph(int y, int x, int symbol)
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
                return y == top ? u'┌' : u'└';
            if (x == right)
                return y == top ? u'┐' : u'┘';
            return u'─';
        }
    }
    if (symbol == '-')
        return u'─';
    return u'│';
}

uint16_t dungeon_glyph(int y, int x, int symbol)
{
    uint16_t glyph;
    switch (symbol) {
    case MONSTER_AQUATOR: return u'♒';
    case MONSTER_BAT: return u'蝠';
    case MONSTER_CENTAUR: return u'♞';
    case MONSTER_DRAGON: return u'龍';
    case MONSTER_EMU: return u'鳥';
    case MONSTER_VENUS_FLYTRAP: return u'❀';
    case MONSTER_GRIFFIN: return u'鷲';
    case MONSTER_HOBGOBLIN: return u'鬼';
    case MONSTER_ICE_MONSTER: return u'❄';
    case MONSTER_JABBERWOCK: return u'怪';
    case MONSTER_KESTREL: return u'隼';
    case MONSTER_LEPRECHAUN: return u'☘';
    case MONSTER_MEDUSA: return u'蛇';
    case MONSTER_NYMPH: return u'✿';
    case MONSTER_ORC: return u'豕';
    case MONSTER_PHANTOM: return u'影';
    case MONSTER_QUAGGA: return u'馬';
    case MONSTER_RATTLESNAKE: return u'⚡';
    case MONSTER_SNAKE: return u'∿';
    case MONSTER_TROLL: return u'巨';
    case MONSTER_BLACK_UNICORN: return u'♘';
    case MONSTER_VAMPIRE: return u'牙';
    case MONSTER_WRAITH: return u'魂';
    case MONSTER_XEROC: return u'◇';
    case MONSTER_YETI: return u'雪';
    case MONSTER_ZOMBIE: return u'☠';
    case '-': case '|': return wall_glyph(y, x, symbol);
    case PASSAGE: {
        unsigned mask = 0;
        if (passage_neighbor(y - 1, x)) mask |= NORTH;
        if (passage_neighbor(y, x + 1)) mask |= EAST;
        if (passage_neighbor(y + 1, x)) mask |= SOUTH;
        if (passage_neighbor(y, x - 1)) mask |= WEST;
        return corridor[mask];
    }
    case '~':    glyph = u'╱'; break;
    case '\\':   glyph = u'╲'; break;
    case DOOR:   glyph = u'▣'; break;
    case FLOOR:  glyph = u'·'; break;
    case PLAYER: glyph = u'♟'; break;
    case TRAP:   glyph = u'⚠'; break;
    case STAIRS: glyph = u'▤'; break;
    case GOLD:   glyph = u'●'; break;
    case POTION: glyph = u'⚗'; break;
    case SCROLL: glyph = u'▧'; break;
    case FOOD:   glyph = u'♨'; break;
    case WEAPON: glyph = u'⚔'; break;
    case ARMOR:  glyph = u'⛨'; break;
    case AMULET: glyph = u'◆'; break;
    case RING:   glyph = u'⚬'; break;
    case STICK:  glyph = u'⚕'; break;
    case MAGIC:  glyph = u'✦'; break;
    default:     glyph = (uint16_t)(unsigned char)symbol; break;
    }
    return glyph;
}

WINDOW *game_screen;
static int dungeon_visible;

void init_game_screen(void)
{
    curs_set(0);
    game_screen = newpad(NUMLINES, NUMCOLS);
    hw = newpad(NUMLINES, NUMCOLS);
    if (!game_screen || !hw) {
        endwin();
        fputs("Cannot allocate dungeon display\n", stderr);
        exit(EXIT_FAILURE);
    }
}

void set_dungeon_visible(int visible)
{
    dungeon_visible = visible;
}

static int draw_window(WINDOW *source, int dungeon, int start, int overlay)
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
    for (int y = 0; y < rows; ++y) {
        int map_row = dungeon && y > 0 && y < STATLINE;
        int display_row = y;
        if (dungeon) {
            if (map_row)
                display_row = MAP_TOP + y - 1;
            else if (y == 0)
                display_row = MESSAGE_ROW;
            else if (y == STATLINE)
                display_row = STATUS_ROW;
        }
        int first = map_row ? left : 0;
        int end = map_row ? left + VIEW_COLS : cols;
        for (int x = first; x < end; ++x) {
            chtype cell = mvwinch(source, y, x);
            int symbol = cell & A_CHARTEXT;
            int width = map_row ? GLYPH_SIZE : TEXT_WIDTH;
            uint16_t glyph = map_row ? dungeon_glyph(y, x, symbol) : symbol;
            int invert = (cell & (A_STANDOUT | A_REVERSE)) != 0;
            if (map_row && symbol == PLAYER && y == hero.y && x == hero.x)
                invert = FALSE;
            pixel_glyph(start * TEXT_WIDTH + (x - first) * width, display_row * GLYPH_SIZE,
                        glyph, width, invert);
        }
    }
    wmove(source, cy, cx);
    pixel_present();
    return OK;
}

int refresh_dungeon(WINDOW *source)
{
    return draw_window(source, TRUE, 0, FALSE);
}

int refresh_game_window(WINDOW *win)
{
    return draw_window(win, dungeon_visible && win == game_screen, 0, FALSE);
}

void refresh_inventory_overlay(WINDOW *win)
{
    draw_window(win, FALSE, NUMCOLS - getmaxx(win), TRUE);
}

int dungeon_input(void)
{
    int key = pixel_read_key();
    if (key == PIXEL_CLOSE)
        leave(0);
    return key;
}
