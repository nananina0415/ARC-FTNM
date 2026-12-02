#include <curses.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include "core/rogue.h"
#include "game/ui/glyph_bitmap.h"

static int failures;
static int map_seed;

static uint32_t map_codepoint(int y, int x, int symbol)
{
    return dungeon_tile_visual(dungeon_tile_at(y, x, symbol)).codepoint;
}

static void expect_tile(int y, int x, int symbol, uint32_t expected)
{
    uint32_t actual = map_codepoint(y, x, symbol);
    if (actual == expected)
        return;
    fprintf(stderr, "seed=%d level=%d (x=%d,y=%d) id=%c expected U+%04X got U+%04X\n",
            map_seed, level, x, y, symbol, expected, actual);
    ++failures;
}

static void check_generated_walls(void)
{
    int i, x, y;
    for (i = 0; i < MAXROOMS; ++i) {
        const struct room *room = &rooms[i];
        int left = room->r_pos.x, right = left + room->r_max.x - 1;
        int top = room->r_pos.y, bottom = top + room->r_max.y - 1;
        if (room->r_flags & (ISGONE | ISMAZE))
            continue;
        expect_tile(top, left, ground_symbol_at(top, left), u'┌');
        expect_tile(top, right, ground_symbol_at(top, right), u'┐');
        expect_tile(bottom, left, ground_symbol_at(bottom, left), u'└');
        expect_tile(bottom, right, ground_symbol_at(bottom, right), u'┘');
        for (x = left + 1; x < right; ++x) {
            expect_tile(top, x, ground_symbol_at(top, x), ground_symbol_at(top, x) == DOOR ? u'▣' : u'─');
            expect_tile(bottom, x, ground_symbol_at(bottom, x), ground_symbol_at(bottom, x) == DOOR ? u'▣' : u'─');
        }
        for (y = top + 1; y < bottom; ++y) {
            expect_tile(y, left, ground_symbol_at(y, left), ground_symbol_at(y, left) == DOOR ? u'▣' : u'│');
            expect_tile(y, right, ground_symbol_at(y, right), ground_symbol_at(y, right) == DOOR ? u'▣' : u'│');
        }
    }
}

static int has_stroke(uint16_t glyph, const uint16_t *shapes)
{
    while (*shapes)
        if (*shapes++ == glyph)
            return 1;
    return 0;
}

static void check_generated_passages(void)
{
    static const struct {
        int dy, dx;
        const uint16_t *shapes;
    } directions[] = {
        {-1, 0, u"╹┃┗┛┻┣┫╋"}, {1, 0, u"╻┃┏┓┳┣┫╋"},
        {0, -1, u"╸━┛┓┳┻┫╋"}, {0, 1, u"╺━┗┏┳┻┣╋"}
    };
    int y, x, i, count = 0;
    for (y = 1; y < STATLINE; ++y) {
        for (x = 0; x < NUMCOLS; ++x) {
            if (ground_symbol_at(y, x) != PASSAGE)
                continue;
            ++count;
            uint32_t glyph = map_codepoint(y, x, PASSAGE);
            for (i = 0; i < 4; ++i) {
                int ny = y + directions[i].dy, nx = x + directions[i].dx;
                int connects = 0;
                if (ny >= 1 && ny < STATLINE && nx >= 0 && nx < NUMCOLS) {
                    connects = terrain_at(ny, nx) == DOOR || terrain_at(ny, nx) == PASSAGE ||
                        ((terrain_flags(ny, nx) & (F_PASS | F_REAL)) == (F_PASS | F_REAL));
                }
                if (has_stroke(glyph, directions[i].shapes) != connects) {
                    fprintf(stderr, "seed=%d level=%d (%d,%d) -> (%d,%d) U+%04X\n",
                            map_seed, level, x, y, nx, ny, glyph);
                    ++failures;
                }
            }
        }
    }
    if (!count) {
        fprintf(stderr, "seed=%d: no generated passages\n", map_seed);
        ++failures;
    }
}

static void check_junction_and_secret_door(void)
{
    int y = 5, x = 20;
    int dy[] = {-1, 0, 1, 0}, dx[] = {0, 1, 0, -1};
    for (int i = 0; i < 4; ++i) {
        set_terrain(y + dy[i], x + dx[i], TERRAIN_PASSAGE);
        set_terrain_flags(y + dy[i], x + dx[i], F_PASS | F_REAL);
    }
    expect_tile(y, x, PASSAGE, u'╋');
    set_terrain(y, x + 1, TERRAIN_VERTICAL);
    set_terrain_flags(y, x + 1, 0);
    expect_tile(y, x, PASSAGE, u'┫');
    set_terrain(y, x + 1, TERRAIN_DOOR);
    set_terrain_flags(y, x + 1, F_REAL);
    expect_tile(y, x, PASSAGE, u'╋');
    set_terrain(y - 1, x, TERRAIN_ROCK);
    set_terrain_flags(y - 1, x, F_PASS);
    expect_tile(y, x, PASSAGE, u'┳');
}

static void 몬스터와_물약을_치우면_아래_통로가_드러난다(void)
{
    coord pos = {0};
    THING potion = {0}, monster = {0};
    pos.y = 5;
    pos.x = 20;
    set_terrain(pos.y, pos.x, TERRAIN_PASSAGE);
    potion.o_type = POTION;
    potion.o_pos = pos;
    attach(lvl_obj, &potion);
    monster.t_disguise = 'B';
    monster.t_pos = pos;
    attach(mlist, &monster);
    if (dungeon_symbol_at(pos.y, pos.x) != 'B' || ground_symbol_at(pos.y, pos.x) != POTION)
        ++failures;
    detach(mlist, &monster);
    if (dungeon_symbol_at(pos.y, pos.x) != POTION)
        ++failures;
    detach(lvl_obj, &potion);
    if (dungeon_symbol_at(pos.y, pos.x) != PASSAGE)
        ++failures;
}

static void 가로벽의_획이_16픽셀을_채우고_옆_칸을_보존한다(void)
{
    uint32_t pixels[16 * 18];
    const uint32_t guard = 0x123456;
    int full_rows = 0;
    for (int i = 0; i < 16 * 18; ++i)
        pixels[i] = guard;
    raster_glyph(pixels + 1, 18, u'─', 16, FALSE);
    for (int y = 0; y < 16; ++y) {
        uint32_t *row = pixels + 18 * y;
        if (row[0] != guard || row[17] != guard)
            ++failures;
        int painted = 0;
        for (int x = 1; x <= 16; ++x)
            painted += row[x] == 0xffffff;
        if (painted == 16)
            ++full_rows;
    }
    if (!full_rows || full_rows == 16)
        ++failures;
}

static void 플레이어는_세로로_길고_문은_정사각형을_유지한다(void)
{
    static const struct {
        uint16_t glyph;
        int square;
    } icons[] = {{u'♟', FALSE}, {u'▣', TRUE}};
    for (size_t i = 0; i < sizeof icons / sizeof *icons; ++i) {
        uint32_t pixels[GLYPH_SIZE][GLYPH_SIZE];
        int left = GLYPH_SIZE, right = -1;
        int top = GLYPH_SIZE, bottom = -1;
        raster_glyph(&pixels[0][0], GLYPH_SIZE, icons[i].glyph, GLYPH_SIZE, FALSE);
        for (int y = 0; y < GLYPH_SIZE; ++y)
            for (int x = 0; x < GLYPH_SIZE; ++x)
                if (pixels[y][x]) {
                    if (x < left) left = x;
                    if (x > right) right = x;
                    if (y < top) top = y;
                    if (y > bottom) bottom = y;
                }
        int width = right - left + 1;
        int height = bottom - top + 1;
        if (width <= 0 || top < 1 || bottom >= GLYPH_SIZE - 1 || left < 1 ||
            (icons[i].square ? (width != height || right != GLYPH_SIZE - 1)
                             : (width >= height || right >= GLYPH_SIZE - 1))) {
            fprintf(stderr, "U+%04X invalid fit (%d,%d)-(%d,%d)\n",
                    icons[i].glyph, left, top, right, bottom);
            ++failures;
        }
    }
}

static void 박스_획이_이웃_칸의_같은_픽셀에서_이어진다(void)
{
    static const struct {
        uint16_t first, second;
        int horizontal;
    } pairs[] = {
        {u'┌', u'─', TRUE}, {u'─', u'┐', TRUE},
        {u'┌', u'│', FALSE}, {u'│', u'┘', FALSE},
        {u'╺', u'━', TRUE}, {u'╋', u'╸', TRUE},
        {u'╻', u'┃', FALSE}, {u'╋', u'╹', FALSE},
    };
    for (size_t i = 0; i < sizeof pairs / sizeof *pairs; ++i) {
        uint32_t first[GLYPH_SIZE][GLYPH_SIZE], second[GLYPH_SIZE][GLYPH_SIZE];
        unsigned outgoing = 0, incoming = 0;
        raster_glyph(&first[0][0], GLYPH_SIZE, pairs[i].first, GLYPH_SIZE, FALSE);
        raster_glyph(&second[0][0], GLYPH_SIZE, pairs[i].second, GLYPH_SIZE, FALSE);
        for (int j = 0; j < GLYPH_SIZE; ++j) {
            uint32_t after = pairs[i].horizontal ? first[j][GLYPH_SIZE - 1] : first[GLYPH_SIZE - 1][j];
            uint32_t before = pairs[i].horizontal ? second[j][0] : second[0][j];
            outgoing |= (after != 0) << j;
            incoming |= (before != 0) << j;
        }
        if (!outgoing || outgoing != incoming) {
            fprintf(stderr, "U+%04X/U+%04X disconnected edges: %04X/%04X\n",
                    pairs[i].first, pairs[i].second, outgoing, incoming);
            ++failures;
        }
    }
}

static void 한글과_숫자는_각자의_너비를_쓴다(void)
{
    uint16_t line[6];
    int columns = decode_text_line(line, "층1층", 4);
    if (columns != 3 || line[0] != u'층' || line[1] != '1' || line[2] != 0) {
        fputs("Mixed Hangul and ASCII must fit without splitting a glyph\n", stderr);
        ++failures;
    }
}

static void 서로게이트와_BMP_밖의_문자는_물음표로_표시한다(void)
{
    uint16_t line[4];
    int columns = decode_text_line(line, "\xED\xA0\x80\xF0\x9F\x98\x80" "1", 3);
    if (columns != 3 || line[0] != '?' || line[1] != '?' || line[2] != '1' || line[3] != 0) {
        fputs("Unsupported code points must become individual replacement glyphs\n", stderr);
        ++failures;
    }
}

static void 한글은_전각_글리프를_사용한다(void)
{
    uint32_t hangul[GLYPH_SIZE * GLYPH_SIZE], fallback[GLYPH_SIZE * GLYPH_SIZE];
    raster_glyph(hangul, GLYPH_SIZE, u'층', GLYPH_SIZE, FALSE);
    raster_glyph(fallback, GLYPH_SIZE, '?', GLYPH_SIZE, FALSE);
    int painted = 0, differs = 0;
    for (int i = 0; i < GLYPH_SIZE * GLYPH_SIZE; ++i) {
        painted |= hangul[i] != 0;
        differs |= hangul[i] != fallback[i];
    }
    if (!painted || !differs) {
        fputs("The Hangul bitmap must contain the requested glyph\n", stderr);
        ++failures;
    }
}

static void check_entity_glyphs(void)
{
    const char symbols[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ@!*?$:)=]/,";
    for (const char *p = symbols; *p; ++p) {
        uint32_t glyph = map_codepoint(1, 0, *p);
        if (glyph <= 127 || glyph > 0x10ffff || (glyph >= 0xd800 && glyph <= 0xdfff)) {
            fprintf(stderr, "id=%c invalid map glyph U+%04X\n", *p, glyph);
            ++failures;
        }
        for (const char *q = symbols; q < p; ++q)
            if (glyph == map_codepoint(1, 0, *q)) {
                fprintf(stderr, "ids %c and %c share U+%04X\n", *p, *q, glyph);
                ++failures;
            }
    }
}

static void write_codepoint(FILE *file, uint32_t codepoint)
{
    char bytes[4];
    size_t count = encode_codepoint_utf8(codepoint, bytes);
    fwrite(bytes, 1, count, file);
}

static int dump_map(const char *path)
{
    FILE *file = fopen(path, "wb");
    if (!file) {
        perror(path);
        return 1;
    }
    for (int y = 1; y < STATLINE; ++y) {
        for (int x = 0; x < NUMCOLS; ++x) {
            int symbol = (x == hero.x && y == hero.y) ? PLAYER : dungeon_symbol_at(y, x);
            write_codepoint(file, map_codepoint(y, x, symbol));
        }
        write_codepoint(file, '\n');
    }
    int failed = ferror(file);
    return fclose(file) != 0 || failed;
}

int main(int argc, char **argv)
{
    map_seed = 2026;
    if (argc > 3) {
        fprintf(stderr, "usage: map-test [seed [map.txt]]\n");
        return 2;
    }
    if (argc >= 2) {
        char *end;
        long parsed = strtol(argv[1], &end, 10);
        if (errno == ERANGE || end == argv[1] || *end || parsed < 0 || parsed > INT_MAX)
            return 2;
        map_seed = (int)parsed;
    }

    seed = map_seed;
    init_probs();
    init_player();
    init_names();
    init_colors();
    init_stones();
    init_materials();
    몬스터와_물약을_치우면_아래_통로가_드러난다();
    for (level = 1; level <= 12; ++level) {
        generate_level();
        check_generated_walls();
        check_generated_passages();
    }
    --level;
    if (argc == 3)
        failures += dump_map(argv[2]);
    check_junction_and_secret_door();
    check_entity_glyphs();
    한글과_숫자는_각자의_너비를_쓴다();
    서로게이트와_BMP_밖의_문자는_물음표로_표시한다();
    한글은_전각_글리프를_사용한다();
    가로벽의_획이_16픽셀을_채우고_옆_칸을_보존한다();
    플레이어는_세로로_길고_문은_정사각형을_유지한다();
    박스_획이_이웃_칸의_같은_픽셀에서_이어진다();
    if (!failures)
        printf("seed=%d: 12 generated levels passed\n", map_seed);
    return failures ? 1 : 0;
}
