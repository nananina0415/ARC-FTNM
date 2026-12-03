#include <stdio.h>
#include <string.h>
#include "assets.h"
#include "game/bot.h"
#include "nnix.h"

enum app_screen { LOADING, LOAD_ERROR, TITLE_SCREEN, SELECT_SCREEN, MATCH_SCREEN, RESULT_SCREEN };
enum title_item { TITLE_SOLO, TITLE_VERSUS, TITLE_SETTINGS, TITLE_EXIT, TITLE_ITEMS };
enum image_id { TITLE_IMAGE, COURT_IMAGE, NET_IMAGE, BALL_IMAGE, FIRST_CHARACTER, IMAGE_COUNT = FIRST_CHARACTER + HAIKYU_CHARACTER_COUNT };
enum action_binding { BIND_JUMP, BIND_RECEIVE, BIND_ATTACK, BIND_BLOCK, BIND_COUNT };
enum { CHARACTER_FRAMES = 24, SETTINGS_SOUND = 1, SETTINGS_FIRST_BINDING = 2,
       SETTINGS_RESET = SETTINGS_FIRST_BINDING + BIND_COUNT, SETTINGS_ROWS };

static const char *const image_urls[FIRST_CHARACTER] = {
    "/asset/start.png", "/asset/background.png", "/asset/net.img.svg", "/asset/ball.img32.svg",
};
static const char *const image_ids[FIRST_CHARACTER] = {"title", "court", "net", "ball"};
static const enum haikyu_panel_key solo_pads[BIND_COUNT] = {
    HAIKYU_PANEL_A, HAIKYU_PANEL_B, HAIKYU_PANEL_C, HAIKYU_PANEL_D,
};
static const enum haikyu_button action_buttons[BIND_COUNT] = {
    HAIKYU_BUTTON_UP, HAIKYU_BUTTON_DOWN, HAIKYU_BUTTON_ACTION, HAIKYU_BUTTON_DOUBLE_UP,
};
static const enum haikyu_panel_key versus_keys[HAIKYU_PLAYER_COUNT][HAIKYU_BUTTON_COUNT] = {
    [HAIKYU_PLAYER_LEFT] = {
        [HAIKYU_BUTTON_LEFT] = HAIKYU_PANEL_LEFT,
        [HAIKYU_BUTTON_RIGHT] = HAIKYU_PANEL_RIGHT,
        [HAIKYU_BUTTON_UP] = HAIKYU_PANEL_UP,
        [HAIKYU_BUTTON_DOWN] = HAIKYU_PANEL_DOWN,
        [HAIKYU_BUTTON_ACTION] = HAIKYU_PANEL_A,
        [HAIKYU_BUTTON_DOUBLE_UP] = HAIKYU_PANEL_W,
    },
    [HAIKYU_PLAYER_RIGHT] = {
        [HAIKYU_BUTTON_LEFT] = HAIKYU_PANEL_B,
        [HAIKYU_BUTTON_RIGHT] = HAIKYU_PANEL_D,
        [HAIKYU_BUTTON_UP] = HAIKYU_PANEL_Y,
        [HAIKYU_BUTTON_DOWN] = HAIKYU_PANEL_C,
        [HAIKYU_BUTTON_ACTION] = HAIKYU_PANEL_X,
        [HAIKYU_BUTTON_DOUBLE_UP] = HAIKYU_PANEL_Z,
    },
};
static const char *const music_urls[] = {"/asset/sound/배경음악.mp3", "/asset/sound/인게임배경음악.mp3"};
static const char settings_key[] = "config_v1";

struct settings {
    bool music, sound;
    unsigned pad[BIND_COUNT];
};

static const struct settings default_settings = {.music = true, .sound = true, .pad = {0, 1, 2, 3}};

struct app {
    struct haikyu_renderer renderer;
    struct haikyu_frame_driver driver;
    struct haikyu_input_system input;
    struct haikyu_effector effector;
    haikyu_image_bitmap *images[IMAGE_COUNT];
    struct haikyu_render_asset assets[IMAGE_COUNT];
    struct haikyu_sprite_frame frames[HAIKYU_CHARACTER_COUNT][CHARACTER_FRAMES];
    haikyu_audio_buffer *sounds[HAIKYU_SOUND_COUNT];
    struct haikyu_match match;
    struct haikyu_bot bot;
    struct settings settings;
    enum app_screen screen;
    unsigned image_count, sound_count;
    unsigned pressed_keys, title_row, settings_row, selection_side;
    unsigned character[HAIKYU_PLAYER_COUNT];
    bool dirty, court_cached, local_match, paused, settings_open, binding, save_failed;
};

static unsigned wrap(int value, unsigned count)
{
    return value < 0 ? count - 1 : (unsigned)value % count;
}

static void apply_settings(struct app *app)
{
    haikyu_effector_set_music_enabled(&app->effector, app->settings.music);
    haikyu_effector_set_sound_enabled(&app->effector, app->settings.sound);
}

static struct settings load_settings(void)
{
    struct settings settings = default_settings;
    char *value = haikyu_local_storage_get_item(settings_key);
    if (value && strlen(value) == 3 + BIND_COUNT && value[0] == '1' &&
        (value[1] == '0' || value[1] == '1') && (value[2] == '0' || value[2] == '1')) {
        unsigned used = 0;
        for (unsigned i = 0; i < BIND_COUNT; ++i) {
            unsigned pad = (unsigned)(value[3 + i] - '0');
            if (pad >= BIND_COUNT)
                break;
            settings.pad[i] = pad;
            used |= 1u << pad;
        }
        if (used == (1u << BIND_COUNT) - 1) {
            settings.music = value[1] == '1';
            settings.sound = value[2] == '1';
        } else {
            settings = default_settings;
        }
    }
    haikyu_local_storage_free_item(value);
    return settings;
}

static void save_settings(struct app *app)
{
    char value[4 + BIND_COUNT] = {'1', '0' + app->settings.music, '0' + app->settings.sound};
    for (unsigned i = 0; i < BIND_COUNT; ++i)
        value[3 + i] = '0' + app->settings.pad[i];
    apply_settings(app);
    app->save_failed = !haikyu_local_storage_set_item(settings_key, value);
}

static void play_sound(struct app *app, enum haikyu_sound sound)
{
    haikyu_effector_play_sound(&app->effector, app->sounds[sound], HAIKYU_NUMBER_ONE);
}

static void match_sound(struct haikyu_game *game, const char *id)
{
    struct haikyu_match *match = game->rules_data;
    for (unsigned i = 0; i < HAIKYU_SOUND_COUNT; ++i)
        if (strcmp(id, haikyu_sound_assets[i].id) == 0) {
            play_sound(match->sound_data, i);
            return;
        }
}

static void set_screen(struct app *app, enum app_screen screen)
{
    app->screen = screen;
    app->dirty = true;
    if (screen == TITLE_SCREEN || screen == MATCH_SCREEN)
        haikyu_effector_play_music(&app->effector, music_urls[screen == MATCH_SCREEN]);
}

static void load_next(struct app *app);

static void load_failed(struct app *app, const char *url)
{
    haikyu_console_warn("asset load failed: %s", url);
    set_screen(app, LOAD_ERROR);
}

static const char *image_url(unsigned i)
{
    return i < FIRST_CHARACTER ? image_urls[i] : haikyu_characters[i - FIRST_CHARACTER].image_url;
}

static void image_loaded(haikyu_image_bitmap *image, void *data)
{
    struct app *app = data;
    unsigned i = app->image_count;
    if (!image) {
        load_failed(app, image_url(i));
        return;
    }
    struct haikyu_render_asset *asset = &app->assets[i];
    app->images[i] = image;
    asset->image = image;
    if (i < FIRST_CHARACTER) {
        asset->id = image_ids[i];
    } else {
        unsigned character = i - FIRST_CHARACTER;
        asset->id = haikyu_characters[character].id;
        asset->frames = app->frames[character];
        asset->frame_count = CHARACTER_FRAMES;
        for (unsigned frame = 0; frame < CHARACTER_FRAMES; ++frame)
            if (!haikyu_sprite_frame_at(image, HAIKYU_SPRITE_CELL, HAIKYU_SPRITE_CELL,
                                        frame, &app->frames[character][frame])) {
                load_failed(app, image_url(i));
                return;
            }
    }
    ++app->image_count;
    app->dirty = true;
    load_next(app);
}

static void sound_loaded(haikyu_audio_buffer *sound, void *data)
{
    struct app *app = data;
    if (!sound)
        haikyu_console_warn("sound load failed: %s", haikyu_sound_assets[app->sound_count].url);
    app->sounds[app->sound_count++] = sound;
    app->dirty = true;
    load_next(app);
}

static void load_next(struct app *app)
{
    if (app->image_count < IMAGE_COUNT) {
        const char *url = image_url(app->image_count);
        if (!haikyu_load_bitmap(url, image_loaded, app))
            load_failed(app, url);
        return;
    }
    while (app->effector.context && app->sound_count < HAIKYU_SOUND_COUNT) {
        const char *url = haikyu_sound_assets[app->sound_count].url;
        if (haikyu_load_sound(app->effector.context, url, sound_loaded, app))
            return;
        haikyu_console_warn("sound load failed: %s", url);
        ++app->sound_count;
    }
    set_screen(app, TITLE_SCREEN);
}

static void reset_game_input(struct app *app)
{
    app->input = (struct haikyu_input_system){.down = {0}};
    for (enum haikyu_player side = HAIKYU_PLAYER_LEFT; side < HAIKYU_PLAYER_COUNT; ++side) {
        haikyu_input_disable_double(&app->input, side, HAIKYU_BUTTON_DOUBLE_UP, true);
        haikyu_input_disable_double(&app->input, side, HAIKYU_BUTTON_DOUBLE_DOWN, true);
    }
}

static void rebind(struct app *app, unsigned pad)
{
    unsigned action = app->settings_row - SETTINGS_FIRST_BINDING;
    for (unsigned i = 0; i < BIND_COUNT; ++i)
        if (app->settings.pad[i] == pad) {
            app->settings.pad[i] = app->settings.pad[action];
            break;
        }
    app->settings.pad[action] = pad;
    app->binding = false;
    app->dirty = true;
    save_settings(app);
    play_sound(app, HAIKYU_SFX_SELECT);
}

static void key_event(struct haikyu_event *event, void *data)
{
    struct app *app = data;
    enum haikyu_panel_key key = haikyu_nnix_panel_key(event);
    if (key == HAIKYU_PANEL_NONE)
        return;
    bool down = event->type == HAIKYU_KEYDOWN;
    if (down)
        app->pressed_keys |= 1u << key;
    if (app->settings_open || app->screen != MATCH_SCREEN || app->paused) {
        if (app->settings_open && app->binding && down)
            for (unsigned pad = 0; pad < BIND_COUNT; ++pad)
                if (solo_pads[pad] == key) {
                    rebind(app, pad);
                    break;
                }
        return;
    }

    haikyu_milliseconds now = haikyu_performance_now();
    if (app->local_match) {
        for (enum haikyu_player side = HAIKYU_PLAYER_LEFT; side < HAIKYU_PLAYER_COUNT; ++side)
            for (enum haikyu_button button = HAIKYU_BUTTON_UP; button < HAIKYU_BUTTON_COUNT; ++button)
                if (versus_keys[side][button] == key) {
                    haikyu_input_set_button(&app->input, side, button, down, now);
                    return;
                }
        return;
    }
    if (key == HAIKYU_PANEL_LEFT || key == HAIKYU_PANEL_RIGHT) {
        haikyu_input_set_button(&app->input, HAIKYU_PLAYER_LEFT,
                                key == HAIKYU_PANEL_LEFT ? HAIKYU_BUTTON_LEFT : HAIKYU_BUTTON_RIGHT, down, now);
        return;
    }
    for (unsigned action = 0; action < BIND_COUNT; ++action) {
        unsigned pad = app->settings.pad[action];
        if (solo_pads[pad] == key) {
            haikyu_input_set_button(&app->input, HAIKYU_PLAYER_LEFT, action_buttons[action], down, now);
            return;
        }
    }
}

static void start_match(struct app *app)
{
    enum haikyu_player first_server = (haikyu_performance_now() / HAIKYU_NUMBER_ONE) & 1;
    haikyu_match_init(&app->match, app->character[0], app->character[1], first_server, match_sound, app);
    app->bot = (struct haikyu_bot){.rally = 0};
    app->paused = false;
    reset_game_input(app);
    set_screen(app, MATCH_SCREEN);
}

static void toggle_settings(struct app *app)
{
    app->settings_open = !app->settings_open;
    app->binding = false;
    app->settings_row = 0;
    app->dirty = true;
    reset_game_input(app);
}

static void settings_tick(struct app *app, bool confirm, bool back, int vertical)
{
    if (back) {
        if (app->binding) {
            app->binding = false;
            app->dirty = true;
        } else {
            toggle_settings(app);
        }
        return;
    }
    if (app->binding)
        return;
    if (vertical) {
        app->settings_row = wrap((int)app->settings_row + vertical, SETTINGS_ROWS);
        play_sound(app, HAIKYU_SFX_CURSOR);
        app->dirty = true;
    }
    if (!confirm)
        return;
    if (app->settings_row == 0)
        app->settings.music = !app->settings.music;
    else if (app->settings_row == SETTINGS_SOUND)
        app->settings.sound = !app->settings.sound;
    else if (app->settings_row == SETTINGS_RESET)
        app->settings = default_settings;
    else
        app->binding = true;
    if (!app->binding)
        save_settings(app);
    play_sound(app, HAIKYU_SFX_SELECT);
    app->dirty = true;
}

static void app_tick(void *data)
{
    struct app *app = data;
    struct haikyu_inputs inputs = haikyu_input_take_tick(&app->input);
    unsigned pressed = app->pressed_keys;
    app->pressed_keys = 0;
    bool right_select = app->local_match && app->screen == SELECT_SCREEN &&
                        app->selection_side == HAIKYU_PLAYER_RIGHT && !app->settings_open;
    bool live_versus = app->local_match && app->screen == MATCH_SCREEN && !app->paused;
    const enum haikyu_panel_key *right_keys = versus_keys[HAIKYU_PLAYER_RIGHT];
    bool confirm = pressed & (1u << (right_select ? right_keys[HAIKYU_BUTTON_ACTION] : HAIKYU_PANEL_W));
    bool back = pressed & (1u << (right_select ? right_keys[HAIKYU_BUTTON_DOUBLE_UP] : HAIKYU_PANEL_X));
    int vertical = !!(pressed & (1u << HAIKYU_PANEL_DOWN)) - !!(pressed & (1u << HAIKYU_PANEL_UP));
    if (app->screen >= TITLE_SCREEN && !live_versus && (pressed & (1u << HAIKYU_PANEL_Y))) {
        toggle_settings(app);
        return;
    }
    if (app->settings_open) {
        settings_tick(app, confirm, back, vertical);
        return;
    }
    switch (app->screen) {
    case LOADING:
        break;
    case LOAD_ERROR:
        if (back)
            haikyu_nnix_stop();
        break;
    case TITLE_SCREEN:
        if (vertical) {
            app->title_row = wrap((int)app->title_row + vertical, TITLE_ITEMS);
            play_sound(app, HAIKYU_SFX_CURSOR);
            app->dirty = true;
        }
        if (back || (confirm && app->title_row == TITLE_EXIT)) {
            haikyu_nnix_stop();
        } else if (confirm) {
            play_sound(app, HAIKYU_SFX_SELECT);
            if (app->title_row == TITLE_SOLO || app->title_row == TITLE_VERSUS) {
                app->local_match = app->title_row == TITLE_VERSUS;
                app->selection_side = HAIKYU_PLAYER_LEFT;
                set_screen(app, SELECT_SCREEN);
            } else {
                toggle_settings(app);
            }
        }
        break;
    case SELECT_SCREEN: {
        unsigned *choice = &app->character[app->selection_side];
        enum haikyu_panel_key left = right_select ? right_keys[HAIKYU_BUTTON_LEFT] : HAIKYU_PANEL_LEFT;
        enum haikyu_panel_key right = right_select ? right_keys[HAIKYU_BUTTON_RIGHT] : HAIKYU_PANEL_RIGHT;
        int horizontal = !!(pressed & (1u << right)) - !!(pressed & (1u << left));
        if (horizontal) {
            *choice = wrap((int)*choice + horizontal, HAIKYU_CHARACTER_COUNT);
            play_sound(app, HAIKYU_SFX_CURSOR);
            app->dirty = true;
        }
        if (back) {
            if (app->selection_side == HAIKYU_PLAYER_LEFT) {
                set_screen(app, TITLE_SCREEN);
            } else {
                app->selection_side = HAIKYU_PLAYER_LEFT;
                app->dirty = true;
            }
        } else if (confirm) {
            play_sound(app, HAIKYU_SFX_SELECT);
            if (app->selection_side == HAIKYU_PLAYER_RIGHT) {
                start_match(app);
            } else {
                app->selection_side = HAIKYU_PLAYER_RIGHT;
                app->dirty = true;
            }
        }
        break;
    }
    case MATCH_SCREEN:
        if (app->local_match ? (pressed & (1u << HAIKYU_PANEL_M)) != 0 : back) {
            app->paused = !app->paused;
            app->dirty = true;
            reset_game_input(app);
        } else if (app->paused) {
            if (confirm)
                set_screen(app, TITLE_SCREEN);
        } else {
            if (!app->local_match)
                inputs.buttons[HAIKYU_PLAYER_RIGHT] = haikyu_bot_buttons(&app->bot, &app->match);
            haikyu_match_tick(&app->match, &inputs);
            if (app->match.phase == HAIKYU_GAME_OVER)
                set_screen(app, RESULT_SCREEN);
            app->dirty = true;
        }
        break;
    case RESULT_SCREEN:
        if (confirm || back)
            set_screen(app, TITLE_SCREEN);
        break;
    }
}

static const char *const light = "#f5f7ff";
static const char *const muted = "#b7c2da";
static const char *const accent = "#ffdc7b";

static struct haikyu_rect rect(int x, int y, int w, int h)
{
    return (struct haikyu_rect){HAIKYU_PX(x), HAIKYU_PX(y), HAIKYU_PX(w), HAIKYU_PX(h)};
}

static void color(haikyu_canvas_context *ctx, const char *value)
{
    haikyu_canvas_set_fill_style(ctx, (struct haikyu_paint){.kind = HAIKYU_PAINT_COLOR, .value.color = value});
}

static void box(haikyu_canvas_context *ctx, const char *fill, int x, int y, int w, int h)
{
    color(ctx, fill);
    haikyu_canvas_fill_rect(ctx, rect(x, y, w, h));
}

static void label(haikyu_canvas_context *ctx, const char *value, const char *fill, const char *font,
                  const char *align, int x, int y)
{
    color(ctx, fill);
    haikyu_canvas_set_font(ctx, font);
    haikyu_canvas_set_text_align(ctx, align);
    haikyu_canvas_fill_text(ctx, value, HAIKYU_PX(x), HAIKYU_PX(y), NULL);
}

static void footer(haikyu_canvas_context *ctx, const char *value)
{
    box(ctx, "#141a2c", 0, HAIKYU_VIEW_HEIGHT - 34, HAIKYU_VIEW_WIDTH, 34);
    label(ctx, value, light, "16px sans-serif", "center", HAIKYU_VIEW_WIDTH / 2, HAIKYU_VIEW_HEIGHT - 17);
}

static char panel_letter(enum haikyu_panel_key key)
{
    return key < HAIKYU_PANEL_W ? 'A' + (key - HAIKYU_PANEL_A) : 'W' + (key - HAIKYU_PANEL_W);
}

static void draw_title(const struct app *app, haikyu_canvas_context *ctx)
{
    if (app->assets[TITLE_IMAGE].image)
        haikyu_canvas_draw_image_scaled(ctx, (struct haikyu_image_source){
            .kind = HAIKYU_IMAGE_BITMAP, .value.bitmap = app->assets[TITLE_IMAGE].image,
        }, rect(0, 0, HAIKYU_VIEW_WIDTH, HAIKYU_VIEW_HEIGHT));
    box(ctx, "#141a2c", 0, 254, HAIKYU_VIEW_WIDTH, 196);
    if (app->screen == LOADING) {
        char progress[48];
        sprintf(progress, "에셋 불러오는 중  %u / %u", app->image_count + app->sound_count,
                IMAGE_COUNT + HAIKYU_SOUND_COUNT);
        label(ctx, progress, light, "22px sans-serif", "center", 400, 340);
    } else if (app->screen == LOAD_ERROR) {
        label(ctx, "haikyu.pak에서 필요한 이미지를 읽을 수 없습니다.", light, "22px sans-serif", "center", 400, 336);
        footer(ctx, "X 나가기");
    } else {
        const char *const rows[TITLE_ITEMS] = {
            [TITLE_SOLO] = "1P 대 AI", [TITLE_VERSUS] = "2인 대전",
            [TITLE_SETTINGS] = "설정", [TITLE_EXIT] = "나가기",
        };
        for (unsigned i = 0; i < TITLE_ITEMS; ++i) {
            int y = 276 + (int)i * 38;
            if (app->title_row == i)
                box(ctx, "#364363", 258, y - 18, 284, 36);
            label(ctx, rows[i], app->title_row == i ? accent : light, "22px sans-serif", "center", 400, y);
        }
        footer(ctx, "↑↓ 선택    W 확인    X 나가기");
    }
}

static void draw_selection(const struct app *app, haikyu_canvas_context *ctx)
{
    box(ctx, "#141a2c", 0, 0, HAIKYU_VIEW_WIDTH, HAIKYU_VIEW_HEIGHT);
    bool left = app->selection_side == HAIKYU_PLAYER_LEFT;
    const char *heading = app->local_match ? (left ? "1P 선수 선택" : "2P 선수 선택") :
                                            (left ? "내 선수 선택" : "상대 선수 선택");
    label(ctx, heading, light, "30px sans-serif", "center", 400, 60);
    unsigned selected = app->character[app->selection_side];
    for (unsigned i = 0; i < HAIKYU_CHARACTER_COUNT; ++i) {
        const struct haikyu_sprite_frame *frame = app->frames[i];
        int x = 30 + (int)i * 149;
        box(ctx, selected == i ? "#364363" : "#212a41", x, 126, 144, 168);
        haikyu_canvas_draw_image_region(ctx, (struct haikyu_image_source){
            .kind = HAIKYU_IMAGE_BITMAP, .value.bitmap = frame->image,
        }, frame->source, rect(x + 18, 136, 108, 108));
        label(ctx, haikyu_characters[i].name, selected == i ? accent : light,
              "15px sans-serif", "center", x + 72, 267);
    }
    const struct haikyu_character *character = &haikyu_characters[selected];
    char stats[96];
    sprintf(stats, "속도 %d   파워 %d%%   체력 %d",
            (int)(character->speed / HAIKYU_NUMBER_ONE),
            (int)((character->power * 100 + HAIKYU_NUMBER_ONE / 2) / HAIKYU_NUMBER_ONE),
            (int)(character->stamina / HAIKYU_NUMBER_ONE));
    label(ctx, stats, muted, "20px sans-serif", "center", 400, 328);
    const char *serves = character->serves & HAIKYU_JUMP_SERVE ? "서브  언더핸드 · 오버핸드 · 점프" :
                         character->serves & HAIKYU_OVERHAND ? "서브  언더핸드 · 오버핸드" : "서브  언더핸드";
    label(ctx, serves, muted, "17px sans-serif", "center", 400, 365);
    if (app->local_match && !left) {
        const enum haikyu_panel_key *keys = versus_keys[HAIKYU_PLAYER_RIGHT];
        char hint[80];
        sprintf(hint, "%c / %c 선택    %c 확인    %c 뒤로", panel_letter(keys[HAIKYU_BUTTON_LEFT]),
                panel_letter(keys[HAIKYU_BUTTON_RIGHT]), panel_letter(keys[HAIKYU_BUTTON_ACTION]),
                panel_letter(keys[HAIKYU_BUTTON_DOUBLE_UP]));
        footer(ctx, hint);
    } else {
        footer(ctx, "←→ 선택    W 확인    X 뒤로    Y 설정");
    }
}

static void draw_versus_controls(const struct haikyu_match *match, haikyu_canvas_context *ctx)
{
    const enum haikyu_panel_key *left = versus_keys[HAIKYU_PLAYER_LEFT];
    const enum haikyu_panel_key *right = versus_keys[HAIKYU_PLAYER_RIGHT];
    char hint[128];
    int floor = HAIKYU_VIEW_HEIGHT - HAIKYU_FLOOR_OFFSET;
    box(ctx, "#141a2c", 0, floor, HAIKYU_VIEW_WIDTH, HAIKYU_FLOOR_OFFSET);
    sprintf(hint, "1P   스틱 ←→ 이동  ↑ 점프  ↓ 리시브    %c 타격    %c 블로킹",
            panel_letter(left[HAIKYU_BUTTON_ACTION]), panel_letter(left[HAIKYU_BUTTON_DOUBLE_UP]));
    label(ctx, hint, accent, "15px sans-serif", "left", 18, floor + 16);
    sprintf(hint, "2P   %c / %c 이동    %c 점프    %c 리시브    %c 타격    %c 블로킹",
            panel_letter(right[HAIKYU_BUTTON_LEFT]), panel_letter(right[HAIKYU_BUTTON_RIGHT]),
            panel_letter(right[HAIKYU_BUTTON_UP]), panel_letter(right[HAIKYU_BUTTON_DOWN]),
            panel_letter(right[HAIKYU_BUTTON_ACTION]), panel_letter(right[HAIKYU_BUTTON_DOUBLE_UP]));
    label(ctx, hint, "#86c9ff", "15px sans-serif", "left", 18, floor + 42);
    label(ctx, "M 일시정지", light, "15px sans-serif", "right", HAIKYU_VIEW_WIDTH - 18, floor + 29);

    if (match->phase == HAIKYU_SERVE_READY || match->phase == HAIKYU_SERVE_TOSS) {
        enum haikyu_player side = match->server;
        sprintf(hint, "%uP 서브    %c %s", (unsigned)side + 1, panel_letter(versus_keys[side][HAIKYU_BUTTON_ACTION]),
                match->phase == HAIKYU_SERVE_READY ? "토스" : "타격");
        box(ctx, "#141a2ceb", 290, 88, 220, 29);
        label(ctx, hint, light, "17px sans-serif", "center", 400, 102);
    }
}

static void draw_solo_controls(const struct app *app, haikyu_canvas_context *ctx)
{
    const struct haikyu_match *match = &app->match;
    char hint[128];
    unsigned attack = app->settings.pad[BIND_ATTACK];
    if (match->phase == HAIKYU_SERVE_READY || match->phase == HAIKYU_SERVE_TOSS) {
        if (match->server == HAIKYU_PLAYER_RIGHT) {
            footer(ctx, "상대 서브    X 일시정지    Y 설정");
            return;
        }
        sprintf(hint, "%c %s    X 일시정지    Y 설정",
                'A' + attack, match->phase == HAIKYU_SERVE_READY ? "토스" : "서브 타격");
    } else {
        sprintf(hint, "%c 점프    %c 리시브    %c 스파이크    %c 블로킹    X 일시정지    Y 설정",
                'A' + app->settings.pad[BIND_JUMP], 'A' + app->settings.pad[BIND_RECEIVE],
                'A' + attack, 'A' + app->settings.pad[BIND_BLOCK]);
    }
    footer(ctx, hint);
}

static void draw_match(struct app *app, haikyu_canvas_context *ctx)
{
    const struct haikyu_match *match = &app->match;
    if (!app->court_cached) {
        haikyu_renderer_clear(&app->renderer);
        haikyu_renderer_draw_layer(&app->renderer, &match->game.scene, HAIKYU_LAYER_BACKGROUND);
        app->court_cached = haikyu_nnix_capture_background();
    } else {
        haikyu_nnix_restore_background();
    }
    haikyu_renderer_draw_layer(&app->renderer, &match->game.scene, HAIKYU_LAYER_ENTITY);
    box(ctx, "#141a2ceb", 192, 12, 416, 68);
    char score[24], sets[32];
    sprintf(score, "%u   :   %u", match->score[HAIKYU_PLAYER_LEFT], match->score[HAIKYU_PLAYER_RIGHT]);
    sprintf(sets, "세트  %u : %u", match->sets[HAIKYU_PLAYER_LEFT], match->sets[HAIKYU_PLAYER_RIGHT]);
    label(ctx, score, light, "28px sans-serif", "center", 400, 34);
    label(ctx, sets, muted, "16px sans-serif", "center", 400, 62);
    for (unsigned side = 0; side < HAIKYU_PLAYER_COUNT; ++side) {
        int x = side == HAIKYU_PLAYER_LEFT ? 204 : 486;
        const struct haikyu_character *character = match->characters[side];
        const int width = 110;
        int filled = (int)((int64_t)match->players[side].stamina * width / character->stamina);
        label(ctx, character->name, light, "15px sans-serif", "center", x + width / 2, 36);
        box(ctx, "#364363", x, 57, width, 6);
        box(ctx, side == HAIKYU_PLAYER_LEFT ? "#ffdc7b" : "#86c9ff", x, 57, filled, 6);
    }
    if (app->local_match)
        draw_versus_controls(match, ctx);
    else
        draw_solo_controls(app, ctx);
    if (app->paused || app->screen == RESULT_SCREEN) {
        box(ctx, "#141a2cf3", 220, 144, 360, 140);
        bool left_won = match->sets[HAIKYU_PLAYER_LEFT] == HAIKYU_SETS_TO_WIN;
        const char *heading = app->local_match ? (left_won ? "1P 승리" : "2P 승리") : (left_won ? "승리" : "패배");
        const char *hint = "W / X 타이틀";
        if (app->paused) {
            heading = "일시정지";
            hint = app->local_match ? "M 계속    W 타이틀    Y 설정" : "X 계속    W 타이틀";
        }
        label(ctx, heading, accent, "32px sans-serif", "center", 400, 190);
        label(ctx, hint, light, "18px sans-serif", "center", 400, 246);
    }
}

static void draw_settings(const struct app *app, haikyu_canvas_context *ctx)
{
    const char *const rows[SETTINGS_ROWS] = {
        "배경음악", "효과음", "AI전 점프", "AI전 리시브", "AI전 토스·타격", "AI전 블로킹", "기본값으로 복원",
    };
    box(ctx, "#141a2c", 160, 35, 480, 380);
    label(ctx, "설정", light, "28px sans-serif", "center", 400, 72);
    for (unsigned i = 0; i < SETTINGS_ROWS; ++i) {
        int y = 112 + (int)i * 34;
        bool selected = i == app->settings_row;
        if (selected)
            box(ctx, "#364363", 188, y - 15, 424, 30);
        label(ctx, rows[i], selected ? accent : light, "18px sans-serif", "left", 212, y);
        char pad[2] = {0};
        const char *value = "";
        if (i < SETTINGS_FIRST_BINDING) {
            value = (i == 0 ? app->settings.music : app->settings.sound) ? "켜짐" : "꺼짐";
        } else if (i < SETTINGS_RESET) {
            pad[0] = 'A' + app->settings.pad[i - SETTINGS_FIRST_BINDING];
            value = selected && app->binding ? "입력 대기" : pad;
        }
        label(ctx, value, selected ? accent : muted, "18px sans-serif", "right", 588, y);
    }
    if (app->save_failed)
        label(ctx, "SD 카드에 설정을 저장하지 못했습니다.", "#ffb59f", "16px sans-serif", "center", 400, 347);
    label(ctx, app->binding ? "A / B / C / D 입력    X 취소" : "↑↓ 선택    W 변경    X 닫기",
          muted, "16px sans-serif", "center", 400, 377);
}

static void app_draw(void *data)
{
    struct app *app = data;
    if (!app->dirty)
        return;
    app->dirty = false;
    haikyu_canvas_context *ctx = app->renderer.context;
    haikyu_canvas_set_text_baseline(ctx, "middle");
    if (app->screen == SELECT_SCREEN)
        draw_selection(app, ctx);
    else if (app->screen == MATCH_SCREEN || app->screen == RESULT_SCREEN)
        draw_match(app, ctx);
    else {
        haikyu_renderer_clear(&app->renderer);
        draw_title(app, ctx);
    }
    if (app->settings_open)
        draw_settings(app, ctx);
    haikyu_nnix_present();
}

int main(void)
{
    struct app app = {.screen = LOADING, .dirty = true, .character = {HINATA, KAGEYAMA}};
    if (!haikyu_renderer_init(&app.renderer, haikyu_document_get_element_by_id("gameCanvas"), app.assets, IMAGE_COUNT))
        return 1;
    haikyu_effector_init(&app.effector);
    app.settings = load_settings();
    apply_settings(&app);
    haikyu_effector_resume(&app.effector);
    reset_game_input(&app);
    haikyu_add_event_listener(HAIKYU_WINDOW, HAIKYU_KEYDOWN, key_event, &app, false);
    haikyu_add_event_listener(HAIKYU_WINDOW, HAIKYU_KEYUP, key_event, &app, false);
    haikyu_frame_start(&app.driver, app_tick, app_draw, &app);
    load_next(&app);
    haikyu_nnix_run();

    haikyu_frame_stop(&app.driver);
    haikyu_remove_event_listener(HAIKYU_WINDOW, HAIKYU_KEYDOWN, key_event, &app);
    haikyu_remove_event_listener(HAIKYU_WINDOW, HAIKYU_KEYUP, key_event, &app);
    haikyu_renderer_destroy(&app.renderer);
    haikyu_nnix_release_background();
    haikyu_effector_destroy(&app.effector);
    for (unsigned i = 0; i < HAIKYU_SOUND_COUNT; ++i)
        haikyu_audio_buffer_destroy(app.sounds[i]);
    for (unsigned i = 0; i < IMAGE_COUNT; ++i)
        haikyu_image_bitmap_destroy(app.images[i]);
    return 0;
}
