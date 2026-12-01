#include "display.h"

#include "assets.h"
#include "platform.h"
#include "unifont.h"
// 레터박스 좌표 변환(nnix). 다른 헤더에 기대지 않아 Windows 빌드에서도 쓴다
#include "../../../nnix-os/kernel/device/letterbox.h"

_Static_assert(FRAME_WIDTH == LETTERBOX_SCREEN_WIDTH && FRAME_HEIGHT == LETTERBOX_SCREEN_HEIGHT, "letterbox screen size");

enum {
    PANEL = 0x211a32, INK = 0xffeed0, MUTED = 0xe2bccc, ACCENT = 0x96dfa8,
    NIGHT_LIGHT = 0xffce57,
    GLYPH_W = 8, GLYPH_H = 16,
    TRAIL_Y = TRACK_Y + 9, TRAIL_SPACING = 37, TRAIL_WIDTH = 12, TRAIL_HEIGHT = 2,
    CELESTIAL_X = VIEW_WIDTH - 23, CELESTIAL_RADIUS = 12,
    TRANSITION_ROWS_PER_FRAME = 4,
    CONTENT_WIDTH = LETTERBOX_PICTURE_WIDTH,
    CONTENT_HEIGHT = LETTERBOX_PICTURE_HEIGHT
};

enum { SKY_BAND, DISTANT_BAND, HORIZON_BAND, GROUND_BAND, BAND_COUNT };

typedef struct {
    uint32_t bands[BAND_COUNT];
    uint32_t track, ground_detail, disk, score_label, score_value, night_light;
} scene_palette_t;

static const scene_palette_t scene_palettes[] = {
    [DAYLIGHT] = {
        .bands = {0xa4d9f4, 0xc6e6ea, 0xd0dfd4, 0x627684},
        .track = 0x8cb1ac, .ground_detail = 0x425966, .disk = 0xfff7db,
        .score_label = 0x243849, .score_value = 0x28574f
    },
    [SUNSET] = {
        .bands = {0xf3d6a7, 0xeec391, 0xe3ac83, 0x70475e},
        .track = 0xd1796e, .ground_detail = 0x55344c, .disk = 0xfff1ca,
        .score_label = 0x342638, .score_value = 0x27574c
    },
    [NIGHT_FULL] = {
        .bands = {0x3e2a5d, 0x594474, 0x8873a8, 0x3c3058},
        .track = 0x9b86b5, .ground_detail = 0x281e40, .disk = 0xefe2f2,
        .score_label = INK, .score_value = ACCENT, .night_light = NIGHT_LIGHT
    },
    [NIGHT_CRESCENT] = {
        .bands = {0x08090d, 0x1d222c, 0x535b6d, 0x272c37},
        .track = 0x8791a1, .ground_detail = 0x151a23, .disk = 0xe7e2cb,
        .score_label = INK, .score_value = ACCENT, .night_light = NIGHT_LIGHT
    },
    [DAWN] = {
        .bands = {0x8ba7ce, 0xa3b5d7, 0xb9c7d5, 0x526378},
        .track = 0xa2b5c7, .ground_detail = 0x37475e, .disk = 0xf4dfcc,
        .score_label = 0x263448, .score_value = 0x164747
    }
};

#ifdef CATJUMP_NNIX
__attribute__((section(".bss")))
#endif
static uint8_t frames[2][FRAME_WIDTH * FRAME_HEIGHT * PIXEL_BYTES] __attribute__((aligned(FRAME_ALIGN)));
static uint8_t* pixels;
static int clip_top, clip_bottom;

enum { PARTICLE_COUNT = 52, MAX_PARTICLE_PIXELS = 7, RAIN_COLOR = 0x73aace, SNOW_COLOR = 0xfffafa };
typedef struct {
    unsigned offset;
    uint32_t color;
} weather_pixel_t;

typedef struct {
    weather_pixel_t pixels[PARTICLE_COUNT * MAX_PARTICLE_PIXELS];
    unsigned count;
} weather_layer_t;

typedef struct {
    const scene_palette_t* upper;
    const scene_palette_t* lower;
    int boundary_y;
} weather_background_t;

static int screen_y(int y)
{
    return letterbox_y(y);
}

static void clear_weather(weather_layer_t* layer)
{
    while (layer->count) {
        const weather_pixel_t mark = layer->pixels[--layer->count];
        uint8_t* p = pixels + mark.offset;
        p[0] = mark.color >> 16;
        p[1] = mark.color >> 8;
        p[2] = mark.color;
    }
}

static void weather_pixel(weather_layer_t* layer, const weather_background_t* background,
                          int x, int y, uint32_t color)
{
    const scene_palette_t* palette = y < background->boundary_y ? background->upper : background->lower;
    const unsigned offset = (y * FRAME_WIDTH + x) * PIXEL_BYTES;
    uint8_t* p = pixels + offset;
    const uint32_t behind = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
    // 강수는 하늘에만 그려서 점수, 캐릭터, 장애물의 윤곽을 보존한다.
    if (behind != palette->bands[SKY_BAND] && behind != palette->bands[DISTANT_BAND] &&
        behind != palette->bands[HORIZON_BAND]) return;
    layer->pixels[layer->count++] = (weather_pixel_t){offset, behind};
    p[0] = color >> 16;
    p[1] = color >> 8;
    p[2] = color;
}

static void draw_weather(const game_t* game, const weather_background_t* background, weather_layer_t* layer)
{
    if (game->weather == WEATHER_CLEAR) return;
    const bool rain = game->weather == WEATHER_RAIN;
    const unsigned sky_height = TRACK_Y * CONTENT_HEIGHT / VIEW_HEIGHT;
    uint32_t seed = game->weather_random;
    for (unsigned i = 0; i < PARTICLE_COUNT; ++i) {
        seed = 1664525u * seed + 1013904223u;
        const unsigned speed = rain ? 5 + (seed & 3) : 1 + (seed & 1);
        const unsigned y = LETTERBOX_TOP +
            ((seed >> 16) + game->ticks * speed) % (sky_height - MAX_PARTICLE_PIXELS);
        const int wave = (int)((game->ticks / 3 + i) % 32);
        const unsigned drift = rain ? game->ticks * 2 : game->ticks / 3 + (wave < 16 ? wave : 31 - wave);
        const unsigned span = CONTENT_WIDTH - MAX_PARTICLE_PIXELS;
        const int x = LETTERBOX_LEFT + 1 + ((seed >> 3) % span + span - drift % span) % span;
        if (rain) {
            for (int j = 0; j < MAX_PARTICLE_PIXELS; ++j)
                weather_pixel(layer, background, x + 2 - j / 3, y + j, RAIN_COLOR);
        } else {
            weather_pixel(layer, background, x, y, SNOW_COLOR);
            weather_pixel(layer, background, x, y + 1, SNOW_COLOR);
            if (i % 3 == 0) {
                weather_pixel(layer, background, x - 1, y + 1, SNOW_COLOR);
                weather_pixel(layer, background, x + 1, y + 1, SNOW_COLOR);
                weather_pixel(layer, background, x, y + 2, SNOW_COLOR);
            }
        }
    }
}

static void fill_pixels(int x, int y, int width, int height, uint32_t color)
{
    int right = x + width, bottom = y + height;
    if (x < 0) x = 0;
    if (y < clip_top) y = clip_top;
    if (right > FRAME_WIDTH) right = FRAME_WIDTH;
    if (bottom > clip_bottom) bottom = clip_bottom;
    if (x >= right || y >= bottom) return;
    int first_x, last_x, first_y, last_y;
    letterbox_cols(x, right - x, LETTERBOX_MERGE, &first_x, &last_x);
    letterbox_rows(y, bottom - y, LETTERBOX_MERGE, &first_y, &last_y);
    const uint8_t red = color >> 16, green = color >> 8, blue = color;
    for (int row = first_y; row < last_y; ++row) {
        uint8_t* p = pixels + (row * FRAME_WIDTH + first_x) * PIXEL_BYTES;
        for (int col = first_x; col < last_x; ++col) {
            *p++ = red;
            *p++ = green;
            *p++ = blue;
        }
    }
}

static void fill(int x, int y, int width, int height, uint32_t color)
{
    fill_pixels(x * FRAME_SCALE, y * FRAME_SCALE, width * FRAME_SCALE, height * FRAME_SCALE, color);
}

static int write_text(int x, int y, const uint16_t* label, int scale, uint32_t color)
{
    for (; *label; ++label) {
        const uint16_t cp = *label;
        const uint16_t* wide = NULL;
        const uint8_t* narrow = _font[(cp >= 32 && cp < 128 ? cp : '?') - 32];
        int width = GLYPH_W;
        if (cp >= 128) {
            for (size_t i = 0; i < sizeof(_font_wide) / sizeof(*_font_wide); ++i) {
                if (_font_wide[i].codepoint != cp) continue;
                wide = _font_wide[i].rows;
                width = 2 * GLYPH_W;
                break;
            }
        }
        for (int row = 0; row < GLYPH_H; ++row) {
            const unsigned bits = wide ? wide[row] : narrow[row];
            for (int col = 0; col < width; ++col) {
                if (bits & (1u << (width - 1 - col))) {
                    fill(x + col * scale, y + row * scale, scale, scale, color);
                }
            }
        }
        x += width * scale;
    }
    return x;
}

static void write_score(int x, int y, uint64_t value, uint32_t color)
{
    uint16_t digits[21];
    uint16_t* cursor = digits + sizeof(digits) / sizeof(*digits);
    *--cursor = 0;
    do {
        *--cursor = '0' + value % 10;
        value /= 10;
    } while (value);
    write_text(x, y, cursor, 1, color);
}

static void draw_sprite(int x, int y, const sprite_t* sprite)
{
    if (x >= VIEW_WIDTH || x + sprite->width <= 0) return;
    const int scale = FRAME_SCALE / sprite->density;
    const int origin_x = x * FRAME_SCALE;
    const int origin_y = y * FRAME_SCALE;
    if (origin_y >= clip_bottom || (y + sprite->height) * FRAME_SCALE <= clip_top) return;
    for (size_t i = 0; i < sprite->count; ++i) {
        const sprite_block_t* part = &sprite->blocks[i];
        fill_pixels(origin_x + part->x * scale, origin_y + part->y * scale,
                    part->width * scale, part->height * scale, part->color);
    }
}

static void paint_background(const scene_palette_t* palette, int x, int y, int width, int height)
{
    static const int band_bottoms[BAND_COUNT] = {
        [SKY_BAND] = 75, [DISTANT_BAND] = 110, [HORIZON_BAND] = TRACK_Y, [GROUND_BAND] = VIEW_HEIGHT
    };
    int band_top = 0;
    for (size_t i = 0; i < BAND_COUNT; ++i) {
        const int top = y > band_top ? y : band_top;
        const int bottom = y + height < band_bottoms[i] ? y + height : band_bottoms[i];
        if (top < bottom) fill(x, top, width, bottom - top, palette->bands[i]);
        band_top = band_bottoms[i];
    }
}

static void draw_disk(int x, int y, int radius, uint32_t color)
{
    for (int row = -radius; row <= radius; ++row) {
        const int pixel_y = (y + row) * FRAME_SCALE;
        if (pixel_y >= clip_bottom || pixel_y + FRAME_SCALE <= clip_top) continue;
        int half_width = radius;
        while (half_width * half_width + row * row > radius * radius) --half_width;
        fill(x - half_width, y + row, 2 * half_width + 1, 1, color);
    }
}

static void draw_background(sky_phase_t phase, const scene_palette_t* palette)
{
    paint_background(palette, 0, 0, VIEW_WIDTH, VIEW_HEIGHT);
    if (phase == NIGHT_FULL || phase == NIGHT_CRESCENT) {
        static const int stars[][2] = {{23, 8}, {67, 14}, {112, 5}, {168, 10}, {211, 7}, {301, 12}};
        for (size_t i = 0; i < sizeof(stars) / sizeof(*stars); ++i) {
            fill(stars[i][0], stars[i][1], 2, 2, palette->disk);
        }
        draw_disk(CELESTIAL_X, 48, CELESTIAL_RADIUS, palette->disk);
        if (phase == NIGHT_CRESCENT) {
            draw_disk(CELESTIAL_X + 6, 44, CELESTIAL_RADIUS - 1, palette->bands[SKY_BAND]);
        }
    } else {
        const int sun_y = phase == DAYLIGHT ? 45 : 62;
        draw_disk(CELESTIAL_X, sun_y, CELESTIAL_RADIUS, palette->disk);
    }
    const sprite_t* cloud = cloud_sprite();
    if (cloud) draw_sprite(239, 3, cloud);
    fill(0, TRACK_Y, VIEW_WIDTH, 1, palette->track);
    fill(29, 224, 26, 2, palette->ground_detail);
    fill(128, 214, 36, 3, palette->ground_detail);
    fill(223, 229, 56, 3, palette->ground_detail);
}

static void draw_trail(const game_t* game, uint32_t color)
{
    const int scroll = (game->distance / SPEED_UNIT * VIEW_WIDTH / WORLD_WIDTH) % TRAIL_SPACING;
    for (int x = -scroll; x < VIEW_WIDTH; x += TRAIL_SPACING) {
        fill(x, TRAIL_Y, TRAIL_WIDTH, TRAIL_HEIGHT, color);
    }
}

static void draw_actor(int x, int y, int width, int height, const sprite_t* sprite,
                       const scene_palette_t* palette, bool erase)
{
    if (x >= WORLD_WIDTH || x + width <= 0) return;
    const int left = x * FRAME_WIDTH / WORLD_WIDTH;
    const int top = TRACK_Y * FRAME_SCALE + (y - WORLD_GROUND) * FRAME_WIDTH / WORLD_WIDTH;
    const int pixel_width = width * FRAME_WIDTH / WORLD_WIDTH;
    const int pixel_height = height * FRAME_WIDTH / WORLD_WIDTH;
    if (erase) {
        paint_background(palette, left / FRAME_SCALE, top / FRAME_SCALE,
                         (pixel_width + 2 * FRAME_SCALE - 2) / FRAME_SCALE,
                         (pixel_height + 2 * FRAME_SCALE - 2) / FRAME_SCALE);
        return;
    }
    if (top >= clip_bottom || top + pixel_height <= clip_top) return;
    const int source_width = sprite->width * sprite->density;
    const int source_height = sprite->height * sprite->density;
    for (size_t i = 0; i < sprite->count; ++i) {
        const sprite_block_t* block = &sprite->blocks[i];
        uint32_t color = block->color;
        if (block->color == SPRITE_NIGHT_LIGHT) {
            if (!palette->night_light) continue;
            color = palette->night_light;
        }
        const int x0 = block->x * pixel_width / source_width;
        const int x1 = (block->x + block->width) * pixel_width / source_width;
        const int y0 = block->y * pixel_height / source_height;
        const int y1 = (block->y + block->height) * pixel_height / source_height;
        fill_pixels(left + x0, top + y0, x1 - x0, y1 - y0, color);
    }
}

static void draw_actors(const game_t* game, screen_t screen, bool blink,
                        const scene_palette_t* palette, bool erase)
{
    for (unsigned i = 0; i < game->hazard_count; ++i) {
        const hazard_t* hazard = &game->hazards[i];
        draw_actor(hazard->x, hazard->y, hazard->width, hazard->height,
                   hazard_sprite(hazard), palette, erase);
    }
    bool ducking = game->duck && screen != FINISHED;
    int height = ducking ? 25 : RUNNER_HEIGHT;
    draw_actor(game->runner_x, game->runner_y + RUNNER_HEIGHT - height,
               ducking ? DUCK_WIDTH : RUNNER_WIDTH, height,
               runner_sprite(game, screen, blink), palette, erase);
}

static void draw_menu(const game_t* game, screen_t screen)
{
    enum { PANEL_X = 113, PANEL_RIGHT = CELESTIAL_X - CELESTIAL_RADIUS - 2,
           TEXT_X = PANEL_X + 12, PANEL_Y = 17, PANEL_HEIGHT = 115 };
    fill(PANEL_X, PANEL_Y, PANEL_RIGHT - PANEL_X, PANEL_HEIGHT, PANEL);
    fill(PANEL_X, PANEL_Y, 3, PANEL_HEIGHT, ACCENT);
    if (screen == TITLE) {
        write_text(TEXT_X, 26, u"골목 질주", 2, INK);
        write_text(TEXT_X, 65, u"A 시작   B 종료", 1, ACCENT);
        write_text(TEXT_X, 88, u"A / 위  점프", 1, MUTED);
        write_text(TEXT_X, 108, u"B / 아래  숙이기", 1, MUTED);
    } else if (screen == PAUSED) {
        write_text(TEXT_X, 26, u"일시정지", 2, INK);
        write_text(TEXT_X, 73, u"A / P  계속하기", 1, ACCENT);
        write_text(TEXT_X, 99, u"B  타이틀", 1, MUTED);
    } else {
        write_text(TEXT_X, 26, u"게임오버", 2, INK);
        const int x = write_text(TEXT_X, 68, u"점수  ", 1, MUTED);
        write_score(x, 68, score(game), ACCENT);
        write_text(TEXT_X, 99, u"A 재시작   B 타이틀", 1, ACCENT);
    }
}

static void draw_scene_rows(const game_t* game, const game_t* previous_game, screen_t screen,
                            bool blink, uint64_t high_score, sky_phase_t phase, int top, int bottom)
{
    if (top >= bottom) return;
    clip_top = top * FRAME_SCALE;
    clip_bottom = bottom * FRAME_SCALE;

    const scene_palette_t* palette = &scene_palettes[phase];
    const bool redraw = !previous_game;
    if (redraw) {
        draw_background(phase, palette);
    } else {
        draw_actors(previous_game, RUNNING, false, palette, true);
        fill(0, TRACK_Y, VIEW_WIDTH, 1, palette->track);
        draw_trail(previous_game, palette->bands[GROUND_BAND]);
    }
    draw_trail(game, palette->track);
    draw_actors(game, screen, blink, palette, false);
    if (screen != RUNNING) {
        draw_menu(game, screen);
        return;
    }

    enum { SCORE_TOP = 17, SCORE_HEIGHT = 22, SCORE_Y = 20, HIGH_SCORE_Y = 43, PAUSE_HINT_Y = 212 };
    if (top < SCORE_TOP + SCORE_HEIGHT && bottom > SCORE_TOP) {
        const uint64_t points = score(game);
        if (redraw || score(previous_game) != points || game->flash_ticks || previous_game->flash_ticks) {
            fill(19, SCORE_TOP, 208, SCORE_HEIGHT, palette->bands[SKY_BAND]);
            const int x = write_text(19, SCORE_Y, u"점수  ", 1, palette->score_label);
            if (!game->flash_ticks || (game->flash_ticks - 1) / (TICKS_PER_SECOND / 4) % 2 == 0)
                write_score(x, SCORE_Y, game->flash_ticks ? game->milestone : points, palette->score_value);
        }
    }
    if (redraw && high_score && top < HIGH_SCORE_Y + GLYPH_H && bottom > HIGH_SCORE_Y) {
        const int x = write_text(19, HIGH_SCORE_Y, u"최고  ", 1, palette->score_label);
        write_score(x, HIGH_SCORE_Y, high_score, palette->score_value);
    }
    if (redraw && top < PAUSE_HINT_Y + GLYPH_H && bottom > PAUSE_HINT_Y)
        write_text(19, PAUSE_HINT_Y, u"P 일시정지", 1, MUTED);
}

void draw_game(const game_t* game, screen_t screen, bool blink, uint64_t high_score)
{
    static unsigned index;
    static bool ready[2];
    static screen_t previous_screen;
    static sky_phase_t background_phase, target_phase;
    static int transition_rows[2];
    static game_t game_at_frame[2];
    static weather_layer_t weather_at_frame[2];

    if (screen != previous_screen || (!ready[0] && !ready[1])) {
        ready[0] = ready[1] = false;
        previous_screen = screen;
        background_phase = target_phase = game->sky;
        transition_rows[0] = transition_rows[1] = VIEW_HEIGHT;
    }

    pixels = frames[index];
    clear_weather(&weather_at_frame[index]);
    if (screen != RUNNING || !ready[index]) {
        draw_scene_rows(game, NULL, screen, blink, high_score, target_phase, 0, VIEW_HEIGHT);
    } else {
        if (background_phase == target_phase && target_phase != game->sky) {
            target_phase = game->sky;
            transition_rows[0] = transition_rows[1] = 0;
        }

        const int previous_rows = transition_rows[index];
        int next_rows = transition_rows[index ^ 1] + TRANSITION_ROWS_PER_FRAME;
        if (next_rows > VIEW_HEIGHT) next_rows = VIEW_HEIGHT;

        // 각 버퍼에서 전환 경계가 새로 지난 줄만 배경부터 그린다.
        const game_t* previous_game = &game_at_frame[index];
        draw_scene_rows(game, previous_game, screen, blink, high_score, target_phase, 0, previous_rows);
        draw_scene_rows(game, NULL, screen, blink, high_score, target_phase, previous_rows, next_rows);
        draw_scene_rows(game, previous_game, screen, blink, high_score, background_phase, next_rows, VIEW_HEIGHT);
        transition_rows[index] = next_rows;
        if (next_rows == VIEW_HEIGHT && transition_rows[index ^ 1] == VIEW_HEIGHT)
            background_phase = target_phase;
    }

    game_at_frame[index] = *game;
    ready[index] = true;
    const weather_background_t weather_background = {
        .upper = &scene_palettes[target_phase], .lower = &scene_palettes[background_phase],
        .boundary_y = screen_y(transition_rows[index] * FRAME_SCALE)
    };
    draw_weather(game, &weather_background, &weather_at_frame[index]);
    platform_present(pixels);
    index ^= 1;
}
