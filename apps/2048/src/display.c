#include "app.h"

#include "platform.h"
#include "unifont.h"

#ifndef MONITOR_LETTERBOX_TOP
enum { MONITOR_LETTERBOX_LEFT = 0, MONITOR_LETTERBOX_RIGHT = 0,
       MONITOR_LETTERBOX_TOP = 0, MONITOR_LETTERBOX_BOTTOM = 0 };
#endif

enum {
    BACKGROUND = 0x101827, PANEL = 0x202e43, BUTTON = 0x263952,
    TEXT = 0xf2f6fb, MUTED = 0xb7c7db, ACCENT = 0x5eeacb, WARNING = 0xffb19b,
    FONT_WIDTH = 8, FONT_HEIGHT = 16, SECONDS_PER_MINUTE = 60,
    CONTENT_WIDTH = FRAME_WIDTH - MONITOR_LETTERBOX_LEFT - MONITOR_LETTERBOX_RIGHT,
    CONTENT_HEIGHT = FRAME_HEIGHT - MONITOR_LETTERBOX_TOP - MONITOR_LETTERBOX_BOTTOM,
    BOARD_X = 36, BOARD_Y = 92, TILE_SIDE = 72, GAP = 8,
    BOARD_WIDTH = BOARD_SIZE * (TILE_SIDE + GAP) + GAP,
    STATS_X = BOARD_X + BOARD_WIDTH + 24, STATS_WIDTH = FRAME_WIDTH - BOARD_X - STATS_X
};

// 빈 프레임버퍼는 시작 시 BSS에서 초기화하고 SD 이미지는 픽셀 데이터를 싣지 않는다.
static uint8_t frames[2][FRAME_HEIGHT * FRAME_WIDTH * PIXEL_BYTES] __attribute__((section(".bss")));
static uint8_t* pixels;

static void fill(int x, int y, int width, int height, uint32_t color)
{
    const int left = MONITOR_LETTERBOX_LEFT + x * CONTENT_WIDTH / FRAME_WIDTH;
    const int right = MONITOR_LETTERBOX_LEFT + (x + width) * CONTENT_WIDTH / FRAME_WIDTH;
    const int top = MONITOR_LETTERBOX_TOP + y * CONTENT_HEIGHT / FRAME_HEIGHT;
    const int bottom = MONITOR_LETTERBOX_TOP + (y + height) * CONTENT_HEIGHT / FRAME_HEIGHT;
    const uint8_t red = color >> 16, green = color >> 8, blue = color;
    for (int row = top; row < bottom; ++row) {
        uint8_t* p = pixels + (row * FRAME_WIDTH + left) * PIXEL_BYTES;
        for (int col = left; col < right; ++col) {
            *p++ = red;
            *p++ = green;
            *p++ = blue;
        }
    }
}

static int glyph_width(uint16_t cp)
{
    return cp < 128 ? FONT_WIDTH : 2 * FONT_WIDTH;
}

static int text_width(const uint16_t* text, int scale)
{
    int width = 0;
    while (*text) width += glyph_width(*text++) * scale;
    return width;
}

static void draw_glyph(int x, int y, uint16_t cp, int scale, uint32_t color)
{
    const int width = glyph_width(cp);
    const uint16_t* wide = 0;
    if (width > FONT_WIDTH) {
        for (unsigned i = 0; i < sizeof(_font_wide) / sizeof(_font_wide[0]); ++i) {
            if (_font_wide[i].codepoint == cp) {
                wide = _font_wide[i].rows;
                break;
            }
        }
    }
    const uint8_t* narrow = _font[(cp >= 32 && cp < 128 ? cp : '?') - 32];
    const int ink_width = wide ? width : FONT_WIDTH;
    for (int row = 0; row < FONT_HEIGHT; ++row) {
        const unsigned mask = wide ? wide[row] : narrow[row];
        for (int col = 0; col < ink_width; ++col) {
            if (mask & (1u << (ink_width - 1 - col))) {
                fill(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

static void draw_text(int x, int y, const uint16_t* text, int scale, uint32_t color)
{
    for (; *text; ++text) {
        draw_glyph(x, y, *text, scale, color);
        x += glyph_width(*text) * scale;
    }
}

static void centered(int x, int y, int width, const uint16_t* text, int scale, uint32_t color)
{
    while (scale > 1 && text_width(text, scale) > width) --scale;
    draw_text(x + (width - text_width(text, scale)) / 2, y, text, scale, color);
}

static void aligned_right(int right, int y, const uint16_t* text, uint32_t color)
{
    draw_text(right - text_width(text, 1), y, text, 1, color);
}

static uint16_t* decimal(uint16_t* out, uint64_t value, int min_digits)
{
    uint16_t reversed[20];
    int size = 0;
    do {
        reversed[size++] = '0' + value % 10;
        value /= 10;
    } while (value != 0 || size < min_digits);
    while (size > 0) *out++ = reversed[--size];
    *out = 0;
    return out;
}

static void format_time(uint16_t out[24], uint64_t ms, bool millisecond_precision)
{
    const uint64_t seconds = ms / MS_PER_SECOND;
    uint16_t* end = decimal(out, seconds / SECONDS_PER_MINUTE, 2);
    *end++ = ':';
    end = decimal(end, seconds % SECONDS_PER_MINUTE, 2);
    if (millisecond_precision) {
        *end++ = '.';
        decimal(end, ms % MS_PER_SECOND, 3);
    }
}

static void menu_item(int x, int y, int width, const uint16_t* label, bool selected)
{
    fill(x, y, width, 28, selected ? ACCENT : BUTTON);
    centered(x, y + 6, width, label, 1, selected ? BACKGROUND : TEXT);
}

static void title_screen(const app_t* app)
{
    enum { BOX_X = BOARD_X, BOX_W = FRAME_WIDTH - 2 * BOX_X, TAB_W = (BOX_W - 24) / 2 };
    centered(0, 22, FRAME_WIDTH, u"2048", 3, TEXT);

    fill(BOX_X, 82, BOX_W, 263, PANEL);
    menu_item(BOX_X + 8, 90, TAB_W, u"2048 도달 시간", !app->show_tiles);
    menu_item(BOX_X + 16 + TAB_W, 90, TAB_W, u"최대 도달 타일", app->show_tiles);

    const uint64_t* entries = app->show_tiles ? app->records.rankings.tiles : app->records.rankings.times_ms;
    if (entries[0] == 0) {
        centered(BOX_X, 220, BOX_W, u"기록이 없습니다", 1, MUTED);
    } else {
        draw_text(BOX_X + 26, 125, u"순위", 1, MUTED);
        const int right = BOX_X + BOX_W - 26;
        aligned_right(right, 125, app->show_tiles ? u"타일" : u"시간", MUTED);
        for (int i = 0; i < RECORD_LIMIT && entries[i] != 0; ++i) {
            const int y = 146 + i * 18;
            uint16_t number[24];
            if (!(i & 1)) fill(BOX_X + 12, y - 1, BOX_W - 24, 18, BUTTON);
            decimal(number, i + 1, 2);
            draw_text(BOX_X + 26, y, number, 1, TEXT);
            if (app->show_tiles) decimal(number, entries[i], 1);
            else format_time(number, entries[i], true);
            aligned_right(right, y, number, TEXT);
        }
    }

    menu_item(176, 359, 288, u"게임 시작", app->selection == START_GAME);
    menu_item(176, 394, 288, u"게임 종료", app->selection == EXIT_GAME);
    centered(0, 439, FRAME_WIDTH, u"좌우 기록 전환   상하 선택   A 확인", 1, MUTED);
    if (app->save_error) centered(0, 459, FRAME_WIDTH, u"기록 저장 실패", 1, WARNING);
}

static void stat(int y, const uint16_t* label, const uint16_t* value)
{
    fill(STATS_X, y, STATS_WIDTH, 64, PANEL);
    draw_text(STATS_X + 14, y + 9, label, 1, MUTED);
    centered(STATS_X + 8, y + 28, STATS_WIDTH - 16, value, 2, TEXT);
}

static void draw_board(const app_t* app, uint64_t elapsed_ms)
{
    static const uint32_t tile_colors[] = {
        0x29384c, 0x354c67, 0x365d79, 0x175e79, 0x17666d, 0x236254,
        0x46538b, 0x664e89, 0x814373, 0x913e56, 0x943f39
    };
    draw_text(BOARD_X, 28, u"2048", 3, TEXT);
    fill(BOARD_X, BOARD_Y, BOARD_WIDTH, BOARD_WIDTH, PANEL);
    for (int y = 0; y < BOARD_SIZE; ++y) {
        for (int x = 0; x < BOARD_SIZE; ++x) {
            const int left = BOARD_X + GAP + x * (TILE_SIDE + GAP);
            const int top = BOARD_Y + GAP + y * (TILE_SIDE + GAP);
            const uint8_t power = app->game.board[y][x];
            const bool goal_tile = power >= GOAL_POWER;
            fill(left, top, TILE_SIDE, TILE_SIDE, goal_tile ? ACCENT : tile_colors[power]);
            if (power != 0) {
                uint16_t number[24];
                decimal(number, tile_value(power), 1);
                const int scale = text_width(number, 2) <= TILE_SIDE ? 2 : 1;
                centered(left, top + (TILE_SIDE - FONT_HEIGHT * scale) / 2, TILE_SIDE,
                         number, scale, goal_tile ? BACKGROUND : TEXT);
            }
        }
    }

    uint16_t number[24];
    decimal(number, app->game.score, 1);
    stat(BOARD_Y, u"현재 점수", number);
    decimal(number, app->records.rankings.best_score, 1);
    stat(BOARD_Y + 76, u"최고 점수", number);
    format_time(number, elapsed_ms, false);
    stat(BOARD_Y + 152, u"경과 시간", number);
    decimal(number, tile_value(app->game.peak), 1);
    stat(BOARD_Y + 228, u"최대 타일", number);

    centered(0, 439, FRAME_WIDTH, u"스틱 이동   P 메뉴", 1, MUTED);
    if (app->save_error) centered(0, 459, FRAME_WIDTH, u"기록 저장 실패", 1, WARNING);
}

static void draw_overlay(const app_t* app)
{
    enum { X = 114, WIDTH = FRAME_WIDTH - 2 * X };
    fill(X, 136, WIDTH, 208, PANEL);
    fill(X, 136, WIDTH, 2, ACCENT);
    if (app->screen == PAUSED) {
        centered(X, 153, WIDTH, u"일시정지", 2, TEXT);
        static const uint16_t* const labels[] = {u"계속하기", u"새 게임", u"타이틀로"};
        for (int i = 0; i < PAUSE_ITEM_COUNT; ++i) {
            menu_item(X + 68, 196 + i * 35, WIDTH - 136, labels[i], app->selection == i);
        }
        centered(X, 316, WIDTH, u"A 확인   B / P 돌아가기", 1, MUTED);
    } else {
        const uint16_t* title;
        const uint16_t* hint;
        if (app->screen == CONFIRM_NEW || app->screen == CONFIRM_TITLE) {
            title = app->screen == CONFIRM_NEW ? u"새 게임을 시작할까요?" : u"타이틀로 돌아갈까요?";
            hint = u"A 확인   B 취소";
        } else {
            title = app->screen == REACHED_GOAL ? u"2048 달성" : u"게임 끝";
            hint = app->round_active ? u"A 계속하기   B 타이틀로" : u"A 새 게임   B 타이틀로";
        }
        centered(X + 12, 176, WIDTH - 24, title, 2, TEXT);
        centered(X, 266, WIDTH, hint, 1, ACCENT);
    }
}

void display(const app_t* app, uint64_t elapsed_ms)
{
    static unsigned next_frame;
    pixels = frames[next_frame];
    next_frame ^= 1;
    fill(0, 0, FRAME_WIDTH, FRAME_HEIGHT, BACKGROUND);
    if (app->screen == TITLE) title_screen(app);
    else {
        draw_board(app, elapsed_ms);
        if (app->screen != PLAYING) draw_overlay(app);
    }
    platform_present(pixels);
}
