#include "app.h"
#include "bgm.h"
#include "platform.h"
#include "unifont.h"
#include <string.h>
#include "../../../nnix-os/kernel/device/letterbox.h"

_Static_assert(FRAME_WIDTH == LETTERBOX_SCREEN_WIDTH && FRAME_HEIGHT == LETTERBOX_SCREEN_HEIGHT,
               "letterbox dimensions");

enum {
    BG = 0x15191c, PANEL = 0x22292d, INSET = 0x1b2225, SLOT = 0x111719,
    TEXT = 0xf4f0db, MUTED = 0xaab8b3, ACCENT = 0xf2c56e, GHOST = 0x5c716c,
    WHITE = 0xffffff, WARNING = 0xffad90,
    CELL = 18, BOARD_X = (FRAME_WIDTH - MAP_W * CELL) / 2, BOARD_Y = 16, BOARD_FRAME = 3,
    SECTION_TOP = BOARD_Y - BOARD_FRAME, SECTION_BOTTOM = BOARD_Y + MAP_H * CELL + BOARD_FRAME,
    SIDE_X = 24, SIDE_W = 180, RIGHT_X = FRAME_WIDTH - SIDE_X - SIDE_W,
    HOLD_BOTTOM = 104, LEVEL_Y = 114, SCORE_Y = 151, STAT_H = 29,
    RANKING_Y = 186, RANK_HEADER_H = 28, RANK_ROW_H = 21, RANK_FOOTER_H = 20,
    RANKING_H = SECTION_BOTTOM - RANKING_Y,
    TIME_Y = 393, QUEUE_TOP = 53, QUEUE_PITCH = 55, QUEUE_BOTTOM = TIME_Y - 10,
    FOOTER_Y = 460,
    FONT_W = 8, FONT_H = 16, MENU_ITEM_H = 28, GHOST_CELL = BLOCK_TYPE_COUNT,
    FIRST_ARROW = 0x2190, LAST_ARROW = 0x2193
};

_Static_assert(RECORD_COUNT == (RANKING_H - RANK_HEADER_H - RANK_FOOTER_H) / RANK_ROW_H,
               "ranking rows fit the left panel");
_Static_assert(NEXT_COUNT == (QUEUE_BOTTOM - QUEUE_TOP) / QUEUE_PITCH,
               "queue entries fit above the clock");

static const uint8_t arrows[][FONT_H] = {
    {[4] = 0x10, 0x20, 0x40, 0xfe, 0x40, 0x20, 0x10},
    {[4] = 0x10, 0x38, 0x54, 0x10, 0x10, 0x10, 0x10},
    {[4] = 0x08, 0x04, 0x02, 0xfe, 0x02, 0x04, 0x08},
    {[4] = 0x10, 0x10, 0x10, 0x10, 0x54, 0x38, 0x10}
};

typedef struct {
    bool valid;
    Screen screen;
    uint8_t board[MAP_H][MAP_W];
    BlockType held, next[NEXT_COUNT];
    uint32_t score, level, rankings[RECORD_COUNT];
    int queue_offset_pixels;
    uint64_t elapsed_seconds;
    int highlighted_rank;
    bool save_error;
} FrameCache;

// HDMI에 제출한 버퍼는 전송이 끝날 때까지 보존하고, 다음 프레임은 다른 버퍼에 그린다.
static uint8_t frames[2][FRAME_WIDTH * FRAME_HEIGHT * PIXEL_BYTES]
    __attribute__((aligned(FRAME_ALIGN)));
static FrameCache cache[2];
static uint8_t *pixels;
static int clip_bottom = FRAME_HEIGHT;

static void fill(int x, int y, int width, int height, uint32_t color)
{
    if (y >= clip_bottom) return;
    if (y + height > clip_bottom) height = clip_bottom - y;
    int left, right, top, bottom;
    letterbox_cols(x, width, LETTERBOX_MERGE, &left, &right);
    letterbox_rows(y, height, LETTERBOX_MERGE, &top, &bottom);
    const uint8_t red = (uint8_t)(color >> 16);
    const uint8_t green = (uint8_t)(color >> 8);
    const uint8_t blue = (uint8_t)color;
    for (int row = top; row < bottom; ++row) {
        uint8_t *out = pixels + (row * FRAME_WIDTH + left) * PIXEL_BYTES;
        for (int col = left; col < right; ++col) {
            *out++ = red;
            *out++ = green;
            *out++ = blue;
        }
    }
}

static int glyph_width(uint16_t cp)
{
    return cp < 128 || (cp >= FIRST_ARROW && cp <= LAST_ARROW) ? FONT_W : FONT_W * 2;
}

static int text_width(const uint16_t *text, int scale)
{
    int width = 0;
    for (; *text; ++text) width += glyph_width(*text);
    return width * scale;
}

static void draw_text(int x, int y, const uint16_t *text, int scale, uint32_t color)
{
    for (; *text; ++text) {
        const uint16_t cp = *text;
        const int advance = glyph_width(cp);
        const uint16_t *wide = NULL;
        if (cp >= 0xac00 && cp <= 0xd7a3) {
            wide = _font_hangul[cp - 0xac00];
        } else if (advance > FONT_W) {
            for (unsigned i = 0; i < sizeof _font_wide / sizeof _font_wide[0]; ++i) {
                if (_font_wide[i].codepoint == cp) {
                    wide = _font_wide[i].rows;
                    break;
                }
            }
        }
        const uint8_t *narrow = cp >= FIRST_ARROW && cp <= LAST_ARROW ?
            arrows[cp - FIRST_ARROW] : _font[(cp >= 32 && cp < 128 ? cp : '?') - 32];
        const int width = wide ? 2 * FONT_W : FONT_W;
        for (int row = 0; row < FONT_H; ++row) {
            const unsigned bits = wide ? wide[row] : narrow[row];
            for (int col = 0; col < width; ++col) {
                if ((bits & (1u << (width - 1 - col))) != 0) {
                    fill(x + col * scale, y + row * scale, scale, scale, color);
                }
            }
        }
        x += advance * scale;
    }
}

static void centered(int x, int y, int width, const uint16_t *text, int scale, uint32_t color)
{
    const int margin = (width - text_width(text, scale)) / 2;
    draw_text(x + margin, y, text, scale, color);
}

static uint16_t *decimal(uint16_t *text, uint32_t value)
{
    uint16_t reverse[10];
    int length = 0;
    do {
        reverse[length++] = '0' + value % 10u;
        value /= 10u;
    } while (value != 0);
    while (length > 0) *text++ = reverse[--length];
    *text = 0;
    return text;
}

static uint16_t *append(uint16_t *out, const uint16_t *text)
{
    while (*text) *out++ = *text++;
    *out = 0;
    return out;
}

// 플레이 화면 아래 조작 안내. 동작마다 설정에서 고른 입력을 보인다
static void controls_hint(const Controls *controls, uint16_t *out)
{
    static const uint16_t *const short_names[ACTION_COUNT] = {
        [ACTION_ROTATE_CCW] = u"반시계", [ACTION_ROTATE_CW] = u"시계",
        [ACTION_HOLD] = u"홀드", [ACTION_HARD_DROP] = u"낙하"
    };
    out = append(out, u"\u2190\u2192" u" 이동  " u"\u2193" u" 내리기");
    for (int i = 0; i < ACTION_COUNT; ++i) {
        out = append(out, u"  ");
        out = append(out, controls_binding_name((Binding)controls->bindings[i]));
        out = append(out, u" ");
        out = append(out, short_names[i]);
    }
    append(out, u"  P 메뉴");
}

static void menu_item(int x, int y, int width, const uint16_t *text, bool chosen)
{
    fill(x, y, width, MENU_ITEM_H, chosen ? ACCENT : INSET);
    centered(x, y + (MENU_ITEM_H - FONT_H) / 2, width, text, 1, chosen ? SLOT : TEXT);
}

static void block_tile(int x, int y, int size, uint8_t tile)
{
    if (tile == GHOST_CELL) {
        fill(x, y, size, size, GHOST);
        fill(x + 1, y + 1, size - 2, size - 2, SLOT);
        return;
    }
    const uint32_t color = BLOCK_COLOR[tile];
    fill(x, y, size, size, color);
    fill(x + 1, y + 1, size - 2, 2, (color & 0xfefefe) / 2 + 0x777777);
    fill(x + 1, y + size - 2, size - 2, 1, (color & 0xfefefe) / 2);
}

static void preview_block(int x, int y, int width, int height, int tile, BlockType type)
{
    if (type == BLOCK_NONE) return;

    Cell cells[BLOCK_CELLS];
    block_cells((Block){.type = type}, cells);
    int top = cells[0].row, bottom = top, left = cells[0].col, right = left;
    for (int i = 1; i < BLOCK_CELLS; ++i) {
        if (cells[i].row < top) top = cells[i].row;
        if (cells[i].row > bottom) bottom = cells[i].row;
        if (cells[i].col < left) left = cells[i].col;
        if (cells[i].col > right) right = cells[i].col;
    }
    const int origin_x = x + (width - (right - left + 1) * tile) / 2;
    const int origin_y = y + (height - (bottom - top + 1) * tile) / 2;
    for (int i = 0; i < BLOCK_CELLS; ++i) {
        block_tile(origin_x + (cells[i].col - left) * tile,
                   origin_y + (cells[i].row - top) * tile, tile - 1, type);
    }
}

static void hold_preview(BlockType held)
{
    const int top = BOARD_Y + 33;
    const int height = HOLD_BOTTOM - top - 9;
    fill(SIDE_X, SECTION_TOP, SIDE_W, HOLD_BOTTOM - SECTION_TOP, PANEL);
    draw_text(SIDE_X + 12, BOARD_Y + 8, u"홀드", 1, MUTED);
    fill(SIDE_X + 8, top, SIDE_W - 16, height, INSET);
    preview_block(SIDE_X, top, SIDE_W, height, 18, held);
}

static void next_preview(const Game *game, int offset)
{
    fill(RIGHT_X, SECTION_TOP, SIDE_W, QUEUE_BOTTOM - SECTION_TOP + 4, PANEL);
    draw_text(RIGHT_X + 12, BOARD_Y + 8, u"다음 블록", 1, MUTED);
    for (int i = 0; i < NEXT_COUNT; ++i) {
        const int y = QUEUE_TOP + i * QUEUE_PITCH;
        fill(RIGHT_X + 8, y, SIDE_W - 16, QUEUE_PITCH - 5, INSET);
        if (i == 0) fill(RIGHT_X + 8, y, 2, QUEUE_PITCH - 5, ACCENT);
    }

    clip_bottom = QUEUE_BOTTOM;
    for (int i = 0; i < NEXT_COUNT; ++i) {
        preview_block(RIGHT_X, QUEUE_TOP + i * QUEUE_PITCH + offset,
                      SIDE_W, QUEUE_PITCH - 5, 16, game->next[i]);
    }
    clip_bottom = FRAME_HEIGHT;
}

static void stat_line(int y, const uint16_t *label, uint32_t value)
{
    uint16_t number[11];
    decimal(number, value);
    fill(SIDE_X, y, SIDE_W, STAT_H, PANEL);
    draw_text(SIDE_X + 12, y + (STAT_H - FONT_H) / 2, label, 1, MUTED);
    draw_text(SIDE_X + SIDE_W - 12 - text_width(number, 1),
              y + (STAT_H - FONT_H) / 2, number, 1, TEXT);
}

static void clock_panel(uint64_t elapsed_seconds)
{
    enum { SECONDS_PER_MINUTE = 60 };
    uint16_t time[14];
    const uint32_t minutes = (uint32_t)(elapsed_seconds / SECONDS_PER_MINUTE);
    const unsigned seconds = elapsed_seconds % SECONDS_PER_MINUTE;
    uint16_t *out = time;
    if (minutes < 10) *out++ = '0';
    out = decimal(out, minutes);
    *out++ = ':';
    *out++ = '0' + seconds / 10;
    *out++ = '0' + seconds % 10;
    *out = 0;

    fill(RIGHT_X, TIME_Y, SIDE_W, SECTION_BOTTOM - TIME_Y, PANEL);
    draw_text(RIGHT_X + 12, TIME_Y + 4, u"시간", 1, MUTED);
    const int scale = text_width(time, 2) <= SIDE_W - 24 ? 2 : 1;
    draw_text(RIGHT_X + SIDE_W - 12 - text_width(time, scale),
              SECTION_BOTTOM - scale * FONT_H - 5, time, scale, TEXT);
}

static void score_row(int x, int y, int width, int height,
                      int index, uint32_t score, const uint16_t *name, bool highlighted)
{
    const uint32_t background = highlighted ? WHITE : ((index & 1) == 0 ? INSET : PANEL);
    const uint32_t foreground = highlighted ? SLOT : TEXT;
    fill(x, y, width, height, score != 0 ? background : PANEL);
    if (score == 0) return;

    const int text_y = y + (height - FONT_H) / 2;
    uint16_t number[11];
    decimal(number, (uint32_t)index + 1);
    draw_text(x + 12, text_y, number, 1, foreground);
    if (name) draw_text(x + 79, text_y, name[0] ? name : u"-", 1, foreground);
    decimal(number, score);
    draw_text(x + width - 12 - text_width(number, 1), text_y, number, 1, foreground);
}

static void ranking_headers(int left, int right, int y, bool show_name)
{
    const uint16_t *score = u"점수";
    draw_text(left, y, u"순위", 1, MUTED);
    if (show_name) draw_text(left + 67, y, u"이름", 1, MUTED);
    draw_text(right - text_width(score, 1), y, score, 1, MUTED);
}

static void live_rankings(const App *app, FrameCache *frame, bool full)
{
    Records displayed = app->records;
    const int highlighted_rank = app->round_active ?
        records_add(&displayed, app->game.score, u"") : app->final_rank;
    if (full) {
        fill(SIDE_X, RANKING_Y, SIDE_W, RANKING_H, PANEL);
        ranking_headers(SIDE_X + 20, SIDE_X + SIDE_W - 20, RANKING_Y + 6, false);
    }
    for (int i = 0; i < RECORD_COUNT; ++i) {
        const bool highlighted = i == highlighted_rank;
        const uint32_t score = displayed.entries[i].score;
        if (full || frame->rankings[i] != score || highlighted != (i == frame->highlighted_rank)) {
            score_row(SIDE_X + 8, RANKING_Y + RANK_HEADER_H + i * RANK_ROW_H,
                      SIDE_W - 16, RANK_ROW_H, i, score, NULL, highlighted);
        }
        frame->rankings[i] = score;
    }
    frame->highlighted_rank = highlighted_rank;
}

static void board_layer(uint8_t tiles[MAP_H][MAP_W], Block block, uint8_t tile)
{
    Cell cells[BLOCK_CELLS];
    block_cells(block, cells);
    for (int i = 0; i < BLOCK_CELLS; ++i) {
        const Cell cell = cells[i];
        if (cell.row >= 0 && cell.row < MAP_H && cell.col >= 0 && cell.col < MAP_W) {
            tiles[cell.row][cell.col] = tile;
        }
    }
}

static void playfield(const App *app, FrameCache *frame, bool full,
                      uint64_t elapsed_seconds, unsigned queue_offset_percent)
{
    const Game *game = &app->game;
    if (full) {
        fill(0, 0, FRAME_WIDTH, FRAME_HEIGHT, BG);
        fill(BOARD_X - BOARD_FRAME, SECTION_TOP, MAP_W * CELL + 2 * BOARD_FRAME,
             SECTION_BOTTOM - SECTION_TOP, PANEL);
        uint16_t hint[96];
        controls_hint(&app->controls, hint);
        centered(0, FOOTER_Y, FRAME_WIDTH, hint, 1, MUTED);
    }

    uint8_t tiles[MAP_H][MAP_W];
    for (int row = 0; row < MAP_H; ++row) {
        for (int col = 0; col < MAP_W; ++col) tiles[row][col] = game->map.cells[row][col];
    }
    if (!game->over) {
        board_layer(tiles, game_landing(game), GHOST_CELL);
        board_layer(tiles, game->active, game->active.type);
    }
    for (int row = 0; row < MAP_H; ++row) {
        for (int col = 0; col < MAP_W; ++col) {
            const uint8_t tile = tiles[row][col];
            if (!full && tile == frame->board[row][col]) continue;
            const int x = BOARD_X + col * CELL, y = BOARD_Y + row * CELL;
            if (tile == BLOCK_NONE) fill(x, y, CELL - 1, CELL - 1, SLOT);
            else block_tile(x, y, CELL - 1, tile);
            frame->board[row][col] = tile;
        }
    }

    const uint32_t level = game_level(game);
    const int queue_offset_pixels = (int)(queue_offset_percent * QUEUE_PITCH / 100);
    if (full || frame->held != game->held) hold_preview(game->held);
    if (full || frame->level != level) stat_line(LEVEL_Y, u"레벨", level);
    if (full || frame->score != game->score) stat_line(SCORE_Y, u"점수", game->score);
    live_rankings(app, frame, full);
    if (full || frame->queue_offset_pixels != queue_offset_pixels ||
        memcmp(frame->next, game->next, sizeof frame->next) != 0) {
        next_preview(game, queue_offset_pixels);
        memcpy(frame->next, game->next, sizeof frame->next);
        frame->queue_offset_pixels = queue_offset_pixels;
    }
    if (full || frame->elapsed_seconds != elapsed_seconds) clock_panel(elapsed_seconds);
    if (full || frame->save_error != app->save_error) {
        const int y = SECTION_BOTTOM - FONT_H - 3;
        fill(SIDE_X, y, SIDE_W, FONT_H, PANEL);
        if (app->save_error) centered(SIDE_X, y, SIDE_W, u"기록 저장 실패", 1, WARNING);
    }
    frame->score = game->score;
    frame->level = level;
    frame->elapsed_seconds = elapsed_seconds;
    frame->held = game->held;
    frame->save_error = app->save_error;
}

static void title(const App *app)
{
    enum {
        BOX_X = 112, BOX_W = FRAME_WIDTH - 2 * BOX_X, BOX_Y = 83,
        ROW_H = 24, BOX_H = RANK_HEADER_H + RECORD_COUNT * ROW_H + 6,
        MENU_PITCH = MENU_ITEM_H + 4
    };
    fill(0, 0, FRAME_WIDTH, FRAME_HEIGHT, BG);
    centered(0, 23, FRAME_WIDTH, u"테트리스", 3, TEXT);

    fill(BOX_X, BOX_Y, BOX_W, BOX_H, PANEL);
    ranking_headers(BOX_X + 24, BOX_X + BOX_W - 24, BOX_Y + 6, true);
    if (app->records.entries[0].score == 0) {
        centered(BOX_X, BOX_Y + (BOX_H + RANK_HEADER_H - FONT_H) / 2,
                 BOX_W, u"아직 기록이 없습니다", 1, MUTED);
    }
    for (int i = 0; i < RECORD_COUNT && app->records.entries[i].score; ++i) {
        const Record *entry = &app->records.entries[i];
        score_row(BOX_X + 12, BOX_Y + RANK_HEADER_H + i * ROW_H,
                  BOX_W - 24, ROW_H, i, entry->score, entry->name, false);
    }

    static const uint16_t *const labels[TITLE_COUNT] = {
        [TITLE_PLAY] = u"게임 시작", [TITLE_SETTINGS] = u"설정", [TITLE_EXIT] = u"종료"
    };
    for (int i = 0; i < TITLE_COUNT; ++i) {
        menu_item(194, BOX_Y + BOX_H + 9 + i * MENU_PITCH, 252, labels[i], app->selection == i);
    }
    if (app->save_error) centered(466, 422, 150, u"기록 저장 실패", 1, WARNING);
    centered(0, FOOTER_Y, FRAME_WIDTH, u"\u2191\u2193" u" 선택  A 확인", 1, MUTED);
}

// 설정 화면: 음악 볼륨, 동작별 입력, 기본 배치, 돌아가기를 한 줄씩 보이고 고른 줄을 강조한다
static void draw_settings(const App *app)
{
    enum {
        PANEL_W = 400, PANEL_X = (FRAME_WIDTH - PANEL_W) / 2, ROW_H = 34, ROWS_Y = 122, PAD = 10,
        PANEL_Y = ROWS_Y - PAD, PANEL_H = SETTINGS_COUNT * ROW_H + 2 * PAD,
        ROW_X = PANEL_X + PAD, ROW_W = PANEL_W - 2 * PAD, TEXT_INSET = 16,
        BAR_W = 120, BAR_H = 6, BAR_X = ROW_X + ROW_W - TEXT_INSET - 6 * FONT_W - 12 - BAR_W
    };
    fill(0, 0, FRAME_WIDTH, FRAME_HEIGHT, BG);
    centered(0, 44, FRAME_WIDTH, u"설정", 3, TEXT);
    fill(PANEL_X, PANEL_Y, PANEL_W, PANEL_H, PANEL);

    for (int row = 0; row < SETTINGS_COUNT; ++row) {
        const int y = ROWS_Y + row * ROW_H;
        const int text_y = y + (ROW_H - FONT_H) / 2;
        const bool chosen = row == app->settings_selection;
        const uint32_t color = chosen ? SLOT : TEXT;
        fill(ROW_X, y + 2, ROW_W, ROW_H - 4, chosen ? ACCENT : INSET);

        const uint16_t *label;
        uint16_t value[12] = {0};
        if (row == SETTINGS_VOLUME) {
            const int volume = bgm_volume();
            uint16_t *suffix = decimal(value, (uint32_t)volume);
            *suffix++ = '%';
            *suffix = 0;
            label = u"음악 볼륨";
            const int bar_y = y + (ROW_H - BAR_H) / 2;
            fill(BAR_X, bar_y, BAR_W, BAR_H, SLOT);
            if (volume > 0) fill(BAR_X, bar_y, BAR_W * volume / BGM_MAX_VOLUME, BAR_H, chosen ? WHITE : ACCENT);
        } else if (row < SETTINGS_DEFAULTS) {
            const Action action = (Action)(row - SETTINGS_FIRST_ACTION);
            label = controls_action_name(action);
            append(value, chosen && app->settings_waiting ? u"입력 대기" :
                   controls_binding_name((Binding)app->controls.bindings[action]));
        } else {
            centered(ROW_X, text_y, ROW_W, row == SETTINGS_DEFAULTS ? u"기본 배치로" : u"돌아가기", 1, color);
            continue;
        }
        draw_text(ROW_X + TEXT_INSET, text_y, label, 1, color);
        draw_text(ROW_X + ROW_W - TEXT_INSET - text_width(value, 1), text_y, value, 1, color);
    }
    if (app->settings_waiting) {
        centered(0, FOOTER_Y, FRAME_WIDTH, u"할당할 입력을 누르세요: A B C D W X Y Z, \u2191", 1, ACCENT);
    } else {
        centered(0, FOOTER_Y, FRAME_WIDTH,
                 u"\u2191\u2193" u" 선택  " u"\u2190\u2192" u" 볼륨  A 확인  B 돌아가기", 1, MUTED);
    }
}

static void draw_name_entry(const NameEntry *entry)
{
    enum { KEY_PITCH = 51, KEY_W = 46, KEY_H = 36, ROW_H = 43, KEYS_Y = 170 };
    const int first_x = (FRAME_WIDTH - (NAME_COLUMNS - 1) * KEY_PITCH - KEY_W) / 2;
    fill(0, 0, FRAME_WIDTH, FRAME_HEIGHT, BG);
    centered(0, 37, FRAME_WIDTH, u"기록 이름 입력", 2, TEXT);
    fill(112, 92, FRAME_WIDTH - 224, 53, PANEL);
    const int text_x = (FRAME_WIDTH - text_width(entry->value, 2) - 2 * FONT_W) / 2;
    draw_text(text_x, 101, entry->value, 2, TEXT);
    draw_text(text_x + text_width(entry->value, 2), 101, u"_", 2, ACCENT);

    const uint16_t *keys = name_keys(entry);
    const int count = name_key_count(entry);
    for (int i = 0; i < count; ++i) {
        const int x = first_x + i % NAME_COLUMNS * KEY_PITCH;
        const int y = KEYS_Y + i / NAME_COLUMNS * ROW_H;
        const bool selected = i == entry->selection;
        const uint16_t character[] = {keys[i], 0};
        const uint16_t *label = character;
        if (i == count - 1) label = entry->latin ? u"한글" : u"ABC";
        else if (keys[i] == ' ') label = u"공백";
        fill(x, y, KEY_W, KEY_H, selected ? ACCENT : PANEL);
        centered(x, y + (KEY_H - FONT_H) / 2, KEY_W, label, 1, selected ? SLOT : TEXT);
    }

    centered(0, 423, FRAME_WIDTH, u"A 입력   B 지우기   W 기록   X 취소", 1, MUTED);
    centered(0, FOOTER_Y, FRAME_WIDTH, u"\u2190\u2192\u2191\u2193" u" 자판 이동", 1, MUTED);
}

static void overlay(const App *app)
{
    enum { X = SIDE_X + SIDE_W, W = RIGHT_X - X, Y = 105, H = 270, BORDER = 2 };
    fill(X, Y, W, H, PANEL);
    fill(X, Y, W, BORDER, ACCENT);
    fill(X, Y + H - BORDER, W, BORDER, ACCENT);
    fill(X, Y + BORDER, BORDER, H - 2 * BORDER, ACCENT);
    fill(X + W - BORDER, Y + BORDER, BORDER, H - 2 * BORDER, ACCENT);
    if (app->screen == PAUSED) {
        centered(X, Y + 18, W, u"일시정지", 2, TEXT);
        static const uint16_t *const labels[PAUSE_COUNT] = {
            [PAUSE_RESUME] = u"계속하기", [PAUSE_RESTART] = u"새 게임",
            [PAUSE_SETTINGS] = u"설정", [PAUSE_TITLE] = u"타이틀로"
        };
        for (int i = 0; i < PAUSE_COUNT; ++i) {
            menu_item(X + 54, Y + 56 + i * (MENU_ITEM_H + 10), W - 108, labels[i], i == app->selection);
        }
        centered(X, Y + H - 45, W, u"A 확인  B / P 계속하기", 1, MUTED);
    } else {
        centered(X, Y + 39, W, u"게임 끝", 2, TEXT);
        uint16_t number[11];
        decimal(number, app->game.score);
        centered(X, Y + 106, W, u"최종 점수", 1, MUTED);
        centered(X, Y + 132, W, number, 2, ACCENT);
        centered(X, Y + H - 52, W, u"A 새 게임  B 타이틀로", 1, MUTED);
    }
}

void display(const App *app, uint64_t elapsed_seconds, unsigned queue_offset_percent)
{
    static unsigned index;
    pixels = frames[index];
    FrameCache *frame = &cache[index];
    index ^= 1;
    if (app->screen == TITLE) {
        title(app);
    } else if (app->screen == SETTINGS) {
        draw_settings(app);
    } else if (app->screen == ENTER_NAME) {
        draw_name_entry(&app->name_entry);
    } else {
        const bool incremental = frame->valid && frame->screen == PLAYING && app->screen == PLAYING;
        playfield(app, frame, !incremental, elapsed_seconds, queue_offset_percent);
        if (app->screen != PLAYING) overlay(app);
    }
    frame->valid = true;
    frame->screen = app->screen;
    platform_present(pixels);
}
