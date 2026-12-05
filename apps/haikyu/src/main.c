#include <stdio.h>
#include <string.h>
#include "assets.h"
#include "controls.h"
#include "game/bot.h"
#include "platform.h"

enum app_screen { LOADING, LOAD_ERROR, TITLE_SCREEN, SELECT_SCREEN, MATCH_SCREEN, RESULT_SCREEN };
enum title_item { TITLE_SOLO, TITLE_VERSUS, TITLE_ITEMS };
enum pause_item { PAUSE_RESUME, PAUSE_SETTINGS, PAUSE_TITLE, PAUSE_ITEMS };
enum image_id { TITLE_IMAGE, COURT_IMAGE, NET_IMAGE, BALL_IMAGE, FIRST_CHARACTER, IMAGE_COUNT = FIRST_CHARACTER + HAIKYU_CHARACTER_COUNT };
enum { CHARACTER_FRAMES = 24, SETTINGS_MUSIC = 0, SETTINGS_SOUND, SETTINGS_FIRST_BINDING,
       SETTINGS_FIRST_TECHNIQUE = SETTINGS_FIRST_BINDING + CONTROL_COUNT,
       SETTINGS_RESET = SETTINGS_FIRST_TECHNIQUE + TECHNIQUE_COUNT, SETTINGS_ROWS };
enum { TECHNIQUE_BINDING_DOUBLE_TAP = CONTROL_DOWN, TECHNIQUE_BINDING_COUNT };
enum { VOLUME_MAX = 100, VOLUME_DEFAULT = VOLUME_MAX / 2, VOLUME_STEP = 5, VOLUME_DIGITS = 3, VOLUME_SAVE_MS = 500,
       VOLUME_REPEAT_DELAY_MS = 300, VOLUME_REPEAT_MS = 85,
       VOLUME_FILE_VERSION = '6', VOLUME_FILE_LENGTH = 1 + VOLUME_DIGITS * SETTINGS_FIRST_BINDING };
enum { ALL_PLAYERS_READY = (1u << HAIKYU_PLAYER_COUNT) - 1,
       CARD_WIDTH = 120, CARD_HEIGHT = 220, CARD_GAP = 20, CARDS_Y = 130,
       CARDS_WIDTH = HAIKYU_CHARACTER_COUNT * CARD_WIDTH + (HAIKYU_CHARACTER_COUNT - 1) * CARD_GAP,
       CARDS_X = (HAIKYU_VIEW_WIDTH - CARDS_WIDTH) / 2, CARD_MARKER_GAP = 11 };
enum { OUTLINE_WIDTH = 2 };
enum { TITLE_ITEM_WIDTH = 320, TITLE_ITEM_HEIGHT = 40, TITLE_ITEM_LEFT = (HAIKYU_VIEW_WIDTH - TITLE_ITEM_WIDTH) / 2,
       TITLE_ITEM_TOP_OFFSET = 10 };
static const int title_item_y[TITLE_ITEMS] = {[TITLE_SOLO] = 304, [TITLE_VERSUS] = 340};

static const char *const image_urls[FIRST_CHARACTER] = {
    "/asset/start.png", "/asset/background.png", "/asset/net.img.svg", "/asset/ball.img32.svg",
};
static const char *const image_ids[FIRST_CHARACTER] = {"title", "court", "net", "ball"};
static const char *const music_urls[] = {"/asset/sound/배경음악.mp3", "/asset/sound/인게임배경음악.mp3"};
static const char settings_key[] = "config_v1";

struct settings {
    int volume[SETTINGS_FIRST_BINDING];
    struct haikyu_controls controls[HAIKYU_PLAYER_COUNT];
};

enum card_marker {
    CARD_LEFT = 1u << 0, CARD_RIGHT = 1u << 1,
    CARD_LEFT_READY = 1u << 2, CARD_RIGHT_READY = 1u << 3
};

struct selection_buffer {
    unsigned markers[HAIKYU_CHARACTER_COUNT];
    bool valid, ready;
};

static struct settings default_settings(void)
{
    struct settings values = {.volume = {[SETTINGS_MUSIC] = VOLUME_DEFAULT, [SETTINGS_SOUND] = VOLUME_DEFAULT}};
    memcpy(values.controls, haikyu_default_controls, sizeof values.controls);
    return values;
}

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
    unsigned pressed_keys, held_keys, game_keys, title_row, pause_row, settings_row;
    unsigned title_buffer_row[HAIKYU_FRAME_BUFFER_COUNT];
    struct selection_buffer selection_buffers[HAIKYU_FRAME_BUFFER_COUNT];
    unsigned selection_ready;
    enum haikyu_player settings_player;
    unsigned binding_pad;
    unsigned character[HAIKYU_PLAYER_COUNT];
    haikyu_milliseconds volume_repeat_at, volume_save_at;
    bool dirty, background_cached, local_match, paused, settings_open, binding, volume_save_failed;
};

static unsigned wrap(int value, unsigned count)
{
    return value < 0 ? count - 1 : (unsigned)value % count;
}

static haikyu_number volume_gain(int volume)
{
    /* 낮은 음량을 더 세밀하게 조절하도록 슬라이더 비율을 제곱해 PCM 게인으로 변환한다. */
    return haikyu_ratio(volume * volume, VOLUME_MAX * VOLUME_MAX);
}

static void apply_settings(struct app *app)
{
    haikyu_effector_set_music_volume(&app->effector, volume_gain(app->settings.volume[SETTINGS_MUSIC]));
    haikyu_effector_set_sound_volume(&app->effector, volume_gain(app->settings.volume[SETTINGS_SOUND]));
}

static bool read_saved_volume(int volumes[SETTINGS_FIRST_BINDING], const char *value)
{
    if (!value)
        return false;
    char version = value[0];
    if (version < '1' || version > VOLUME_FILE_VERSION)
        return false;
    bool volume_toggle = version == '1';
    unsigned digits = volume_toggle ? 1 : VOLUME_DIGITS;
    size_t length = strlen(value);
    /* 1~5 형식에서는 버전과 음량이 조작 필드 앞에 놓인다. */
    if (length < 1 + digits * SETTINGS_FIRST_BINDING || (version == VOLUME_FILE_VERSION && length != VOLUME_FILE_LENGTH))
        return false;
    const char *field = value + 1;
    for (unsigned row = SETTINGS_MUSIC; row < SETTINGS_FIRST_BINDING; ++row) {
        int volume = 0;
        for (unsigned digit = 0; digit < digits; ++digit) {
            if (*field < '0' || *field > '9')
                return false;
            volume = volume * 10 + (*field++ - '0');
        }
        if (volume > (volume_toggle ? 1 : VOLUME_MAX))
            return false;
        volumes[row] = volume_toggle ? volume * VOLUME_DEFAULT : volume;
    }
    return true;
}

static struct settings load_settings(void)
{
    struct settings settings = default_settings();
    char *value = haikyu_local_storage_get_item(settings_key);
    bool valid = read_saved_volume(settings.volume, value);
    haikyu_local_storage_free_item(value);
    return valid ? settings : default_settings();
}

static void save_volume_settings(struct app *app)
{
    char value[VOLUME_FILE_LENGTH + 1] = {VOLUME_FILE_VERSION};
    char *field = value + 1;
    for (unsigned row = SETTINGS_MUSIC; row < SETTINGS_FIRST_BINDING; ++row) {
        int volume = app->settings.volume[row];
        for (unsigned digit = VOLUME_DIGITS; digit > 0; --digit) {
            field[digit - 1] = '0' + volume % 10;
            volume /= 10;
        }
        field += VOLUME_DIGITS;
    }
    app->volume_save_at = 0;
    app->volume_save_failed = !haikyu_local_storage_set_item(settings_key, value);
    app->dirty = true;
}

static void play_sound(struct app *app, enum haikyu_sound sound)
{
    haikyu_number gain = sound == HAIKYU_SFX_HARD || sound == HAIKYU_SFX_SOFT ?
                         HAIKYU_NUMBER_ONE * 2 : HAIKYU_NUMBER_ONE;
    haikyu_effector_play_sound(&app->effector, app->sounds[sound], gain);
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
    /* 경기 결과 화면은 마지막 경기의 코트를 그대로 배경으로 쓴다. */
    if (app->screen != MATCH_SCREEN || screen != RESULT_SCREEN)
        app->background_cached = false;
    app->screen = screen;
    app->dirty = true;
    if (screen == TITLE_SCREEN || screen == MATCH_SCREEN)
        haikyu_effector_play_music(&app->effector, music_urls[screen == MATCH_SCREEN]);
}

static void app_resize(struct haikyu_event *event, void *data)
{
    (void)event;
    struct app *app = data;
    app->background_cached = false;
    app->dirty = true;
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
    app->game_keys = 0;
}

static void rebind(struct app *app, unsigned pad)
{
    unsigned action = app->settings_row - SETTINGS_FIRST_BINDING;
    enum haikyu_player side = app->settings_player;
    enum haikyu_panel_key *keys = app->settings.controls[side].keys;
    enum haikyu_panel_key key = haikyu_default_controls[side].keys[pad];
    for (unsigned i = 0; i < CONTROL_COUNT; ++i)
        if (keys[i] == key) {
            keys[i] = keys[action];
            break;
        }
    keys[action] = key;
    if (app->screen == SELECT_SCREEN)
        app->background_cached = false;
    app->binding = false;
    app->dirty = true;
    play_sound(app, HAIKYU_SFX_SELECT);
}

static unsigned technique_binding(const struct haikyu_controls *controls, enum haikyu_technique technique)
{
    return controls->double_taps & (1u << technique) ? TECHNIQUE_BINDING_DOUBLE_TAP :
           (unsigned)controls->chords[technique];
}

static void rebind_technique(struct app *app)
{
    struct haikyu_controls *controls = &app->settings.controls[app->settings_player];
    unsigned technique = app->settings_row - SETTINGS_FIRST_TECHNIQUE;
    if (app->binding_pad == TECHNIQUE_BINDING_DOUBLE_TAP) {
        controls->double_taps |= 1u << technique;
    } else {
        enum haikyu_control *chords = controls->chords;
        for (unsigned i = 0; i < TECHNIQUE_COUNT; ++i)
            if ((unsigned)chords[i] == app->binding_pad) {
                chords[i] = chords[technique];
                break;
            }
        chords[technique] = app->binding_pad;
        controls->double_taps &= ~(1u << technique);
    }
    app->binding = false;
    app->dirty = true;
    play_sound(app, HAIKYU_SFX_SELECT);
}

static void key_event(struct haikyu_event *event, void *data)
{
    struct app *app = data;
    enum haikyu_panel_key key = haikyu_port_panel_key(event);
    if (key == HAIKYU_PANEL_NONE)
        return;
    bool down = event->type == HAIKYU_KEYDOWN;
    if (down) {
        app->held_keys |= 1u << key;
        app->pressed_keys |= 1u << key;
    } else {
        app->held_keys &= ~(1u << key);
    }
    if (app->settings_open || app->screen != MATCH_SCREEN || app->paused)
        return;
    app->game_keys = down ? app->game_keys | (1u << key) : app->game_keys & ~(1u << key);
}

static void pointer_event(struct haikyu_event *event, void *data)
{
    struct app *app = data;
    if (app->settings_open)
        return;
    int x = event->data.pointer.client_x / HAIKYU_NUMBER_ONE;
    int y = event->data.pointer.client_y / HAIKYU_NUMBER_ONE;
    bool right = event->data.pointer.button == 2;
    if (!right && app->screen == TITLE_SCREEN) {
        for (unsigned row = 0; row < TITLE_ITEMS; ++row) {
            if (y < title_item_y[row] - 10 || y > title_item_y[row] + 30)
                continue;
            if (app->title_row == row) {
                app->pressed_keys |= 1u << HAIKYU_PANEL_A;
            } else {
                app->title_row = row;
                play_sound(app, HAIKYU_SFX_CURSOR);
                app->dirty = true;
            }
            return;
        }
    }
    if (app->screen != SELECT_SCREEN || y < CARDS_Y || y >= CARDS_Y + CARD_HEIGHT ||
        x < CARDS_X || x >= CARDS_X + CARDS_WIDTH)
        return;
    unsigned position = x - CARDS_X;
    unsigned card = position / (CARD_WIDTH + CARD_GAP);
    if (position % (CARD_WIDTH + CARD_GAP) >= CARD_WIDTH)
        return;
    enum haikyu_player side = right && app->local_match ? HAIKYU_PLAYER_RIGHT : HAIKYU_PLAYER_LEFT;
    unsigned ready = 1u << side;
    if (app->character[side] == card) {
        app->selection_ready ^= ready;
    } else {
        app->character[side] = card;
        app->selection_ready &= ~ready;
    }
    play_sound(app, app->selection_ready & ready ? HAIKYU_SFX_SELECT : HAIKYU_SFX_CURSOR);
    app->dirty = true;
}

static void start_match(struct app *app)
{
    enum haikyu_player first_server = (haikyu_performance_now() / HAIKYU_NUMBER_ONE) & 1;
    haikyu_match_init(&app->match, app->character[0], app->character[1], first_server, match_sound, app);
    app->bot = (struct haikyu_bot){.tick = 0};
    play_sound(app, HAIKYU_SFX_CROWD);
    app->paused = false;
    reset_game_input(app);
    set_screen(app, MATCH_SCREEN);
}

static void toggle_settings(struct app *app)
{
    if (app->settings_open && app->volume_save_at)
        save_volume_settings(app);
    app->settings_open = !app->settings_open;
    app->binding = false;
    app->settings_row = 0;
    app->settings_player = HAIKYU_PLAYER_LEFT;
    app->volume_repeat_at = 0;
    app->dirty = true;
    reset_game_input(app);
}

static int horizontal_axis(unsigned keys)
{
    return !!(keys & (1u << HAIKYU_PANEL_RIGHT)) - !!(keys & (1u << HAIKYU_PANEL_LEFT));
}

static void adjust_volume(struct app *app, unsigned pressed)
{
    haikyu_milliseconds now = haikyu_performance_now();
    int direction = horizontal_axis(pressed);
    int held = horizontal_axis(app->held_keys);
    if (direction) {
        app->volume_repeat_at = held ? now + (haikyu_milliseconds)VOLUME_REPEAT_DELAY_MS * HAIKYU_NUMBER_ONE : 0;
    } else if (held && app->volume_repeat_at && now >= app->volume_repeat_at) {
        direction = held;
        app->volume_repeat_at = now + (haikyu_milliseconds)VOLUME_REPEAT_MS * HAIKYU_NUMBER_ONE;
    } else if (!held) {
        app->volume_repeat_at = 0;
    }
    if (!direction)
        return;
    int *volume = &app->settings.volume[app->settings_row];
    int next = *volume + direction * VOLUME_STEP;
    next = next < 0 ? 0 : next > VOLUME_MAX ? VOLUME_MAX : next;
    if (*volume == next)
        return;
    *volume = next;
    apply_settings(app);
    if (app->settings_row == SETTINGS_SOUND)
        play_sound(app, HAIKYU_SFX_CURSOR);
    app->volume_save_at = now + (haikyu_milliseconds)VOLUME_SAVE_MS * HAIKYU_NUMBER_ONE;
    app->dirty = true;
}

static void settings_tick(struct app *app, bool confirm, bool back, int vertical, unsigned pressed)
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
    if (app->binding) {
        bool technique = app->settings_row >= SETTINGS_FIRST_TECHNIQUE;
        int horizontal = horizontal_axis(pressed);
        if (horizontal) {
            app->binding_pad = wrap((int)app->binding_pad + horizontal, technique ? TECHNIQUE_BINDING_COUNT : CONTROL_COUNT);
            play_sound(app, HAIKYU_SFX_CURSOR);
            app->dirty = true;
        }
        if (confirm) {
            if (technique)
                rebind_technique(app);
            else
                rebind(app, app->binding_pad);
        }
        return;
    }
    if (vertical) {
        app->settings_row = wrap((int)app->settings_row + vertical, SETTINGS_ROWS);
        app->volume_repeat_at = 0;
        play_sound(app, HAIKYU_SFX_CURSOR);
        app->dirty = true;
    }
    if (app->settings_row < SETTINGS_FIRST_BINDING) {
        adjust_volume(app, pressed);
        return;
    }
    int horizontal = horizontal_axis(pressed);
    if (horizontal && app->settings_row < SETTINGS_RESET) {
        app->settings_player = horizontal < 0 ? HAIKYU_PLAYER_LEFT : HAIKYU_PLAYER_RIGHT;
        play_sound(app, HAIKYU_SFX_CURSOR);
        app->dirty = true;
    }
    if (!confirm)
        return;
    if (app->settings_row == SETTINGS_RESET) {
        memcpy(app->settings.controls, haikyu_default_controls, sizeof app->settings.controls);
        if (app->screen == SELECT_SCREEN)
            app->background_cached = false;
    } else if (app->settings_row >= SETTINGS_FIRST_TECHNIQUE) {
        unsigned technique = app->settings_row - SETTINGS_FIRST_TECHNIQUE;
        const struct haikyu_controls *controls = &app->settings.controls[app->settings_player];
        app->binding_pad = technique_binding(controls, technique);
        app->binding = true;
    } else {
        enum haikyu_player side = app->settings_player;
        enum haikyu_panel_key key = app->settings.controls[side].keys[app->settings_row - SETTINGS_FIRST_BINDING];
        for (unsigned i = 0; i < CONTROL_COUNT; ++i)
            if (haikyu_default_controls[side].keys[i] == key) {
                app->binding_pad = i;
                break;
            }
        app->binding = true;
    }
    play_sound(app, HAIKYU_SFX_SELECT);
    app->dirty = true;
}

static void set_paused(struct app *app, bool paused)
{
    app->paused = paused;
    app->pause_row = PAUSE_RESUME;
    app->dirty = true;
    reset_game_input(app);
}

static void pause_tick(struct app *app, bool confirm, bool back, int vertical)
{
    if (back) {
        set_paused(app, false);
        return;
    }
    if (vertical) {
        app->pause_row = wrap((int)app->pause_row + vertical, PAUSE_ITEMS);
        play_sound(app, HAIKYU_SFX_CURSOR);
        app->dirty = true;
    }
    if (!confirm)
        return;
    play_sound(app, HAIKYU_SFX_SELECT);
    if (app->pause_row == PAUSE_RESUME) {
        set_paused(app, false);
    } else if (app->pause_row == PAUSE_SETTINGS) {
        toggle_settings(app);
    } else {
        set_paused(app, false);
        set_screen(app, TITLE_SCREEN);
    }
}

static enum haikyu_panel_key selection_cancel_key(const struct app *app, unsigned side)
{
    return app->local_match ? app->settings.controls[side].keys[CONTROL_SPECIAL] : HAIKYU_PANEL_B;
}

static void select_tick(struct app *app, unsigned pressed)
{
    bool was_ready = app->selection_ready == ALL_PLAYERS_READY;
    bool start_pressed = false;
    unsigned human_players = app->local_match ? HAIKYU_PLAYER_COUNT : 1;
    for (unsigned side = 0; side < human_players; ++side) {
        const enum haikyu_panel_key *keys = app->settings.controls[side].keys;
        unsigned ready = 1u << side;
        bool pick = pressed & (1u << keys[CONTROL_ATTACK]);
        if (pressed & (1u << selection_cancel_key(app, side))) {
            if (app->selection_ready & ready) {
                app->selection_ready &= ~ready;
                play_sound(app, HAIKYU_SFX_CURSOR);
                app->dirty = true;
            }
            continue;
        }
        if (app->selection_ready & ready) {
            start_pressed |= pick;
            continue;
        }
        if (pick) {
            app->selection_ready |= ready;
            play_sound(app, HAIKYU_SFX_SELECT);
            app->dirty = true;
            continue;
        }
        int direction = !!(pressed & (1u << keys[CONTROL_RIGHT])) - !!(pressed & (1u << keys[CONTROL_LEFT]));
        if (direction) {
            app->character[side] = wrap((int)app->character[side] + direction, HAIKYU_CHARACTER_COUNT);
            play_sound(app, HAIKYU_SFX_CURSOR);
            app->dirty = true;
        }
    }
    if (was_ready && app->selection_ready == ALL_PLAYERS_READY && start_pressed) {
        play_sound(app, HAIKYU_SFX_SELECT);
        start_match(app);
    }
}

static void app_tick(void *data)
{
    struct app *app = data;
    if (app->volume_save_at && haikyu_performance_now() >= app->volume_save_at)
        save_volume_settings(app);
    unsigned pressed = app->pressed_keys;
    app->pressed_keys = 0;
    bool confirm = pressed & (1u << HAIKYU_PANEL_A);
    bool back = pressed & (1u << HAIKYU_PANEL_B);
    bool menu = pressed & (1u << HAIKYU_PANEL_M);
    int vertical = !!(pressed & (1u << HAIKYU_PANEL_DOWN)) - !!(pressed & (1u << HAIKYU_PANEL_UP));
    if (app->screen == SELECT_SCREEN && (pressed & (1u << HAIKYU_PANEL_P))) {
        if (app->settings_open)
            toggle_settings(app);
        set_screen(app, TITLE_SCREEN);
        return;
    }
    if (app->settings_open) {
        settings_tick(app, confirm, back || menu, vertical, pressed);
        return;
    }
    if (menu && (app->screen == TITLE_SCREEN || app->screen == SELECT_SCREEN || app->screen == RESULT_SCREEN)) {
        toggle_settings(app);
        return;
    }
    switch (app->screen) {
    case LOADING:
        break;
    case LOAD_ERROR:
        if (back)
            haikyu_port_stop();
        break;
    case TITLE_SCREEN:
        if (vertical) {
            app->title_row = wrap((int)app->title_row + vertical, TITLE_ITEMS);
            play_sound(app, HAIKYU_SFX_CURSOR);
            app->dirty = true;
        }
        if (back) {
            haikyu_port_stop();
        } else if (confirm) {
            play_sound(app, HAIKYU_SFX_SELECT);
            app->local_match = app->title_row == TITLE_VERSUS;
            app->selection_ready = app->local_match ? 0 : 1u << HAIKYU_PLAYER_RIGHT;
            app->character[HAIKYU_PLAYER_LEFT] = HINATA;
            app->character[HAIKYU_PLAYER_RIGHT] = app->local_match ? KAGEYAMA :
                (haikyu_performance_now() >> 8) % HAIKYU_CHARACTER_COUNT;
            set_screen(app, SELECT_SCREEN);
        }
        break;
    case SELECT_SCREEN:
        select_tick(app, pressed);
        break;
    case MATCH_SCREEN:
        if (app->paused) {
            pause_tick(app, confirm, back || menu, vertical);
        } else if (menu) {
            set_paused(app, true);
        } else {
            haikyu_milliseconds now = haikyu_performance_now();
            unsigned humans = app->local_match ? HAIKYU_PLAYER_COUNT : 1;
            for (unsigned side = 0; side < humans; ++side)
                haikyu_controls_tick(&app->input, side, &app->settings.controls[side], app->game_keys, pressed, now);
            struct haikyu_inputs inputs = haikyu_input_take_tick(&app->input);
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

static void outline(haikyu_canvas_context *ctx, const char *stroke, int x, int y, int width, int height, int radius)
{
    haikyu_canvas_set_stroke_style(ctx, (struct haikyu_paint){.kind = HAIKYU_PAINT_COLOR, .value.color = stroke});
    haikyu_canvas_set_line_width(ctx, HAIKYU_PX(OUTLINE_WIDTH));
    haikyu_canvas_begin_path(ctx);
    haikyu_canvas_round_rect(ctx, rect(x, y, width, height), HAIKYU_PX(radius));
    haikyu_canvas_stroke(ctx);
}

static void draw_title_background(const struct app *app, haikyu_canvas_context *ctx)
{
    haikyu_renderer_clear(&app->renderer);
    if (app->assets[TITLE_IMAGE].image)
        haikyu_canvas_draw_image_scaled(ctx, (struct haikyu_image_source){
            .kind = HAIKYU_IMAGE_BITMAP, .value.bitmap = app->assets[TITLE_IMAGE].image,
        }, rect(0, 0, HAIKYU_VIEW_WIDTH, HAIKYU_VIEW_HEIGHT));
}

static void draw_loading(const struct app *app, haikyu_canvas_context *ctx)
{
    draw_title_background(app, ctx);
    if (app->screen == LOADING) {
        char progress[48];
        sprintf(progress, "에셋 불러오는 중  %u / %u", app->image_count + app->sound_count,
                IMAGE_COUNT + HAIKYU_SOUND_COUNT);
        box(ctx, "#141a2cdb", 240, 319, 320, 42);
        label(ctx, progress, light, "22px sans-serif", "center", 400, 340);
    } else {
        box(ctx, "#141a2cdb", 110, 315, 580, 42);
        label(ctx, "haikyu.pak에서 필요한 이미지를 읽을 수 없습니다.", light, "22px sans-serif", "center", 400, 336);
        footer(ctx, "B 나가기");
    }
}

static void draw_title(struct app *app, haikyu_canvas_context *ctx)
{
    /* 출력 버퍼마다 마지막으로 그린 테두리가 다를 수 있다. */
    unsigned *buffer_row = &app->title_buffer_row[haikyu_port_draw_buffer_index()];
    if (!app->background_cached) {
        draw_title_background(app, ctx);
        app->background_cached = haikyu_port_capture_background();
        for (unsigned i = 0; i < HAIKYU_FRAME_BUFFER_COUNT; ++i)
            app->title_buffer_row[i] = TITLE_ITEMS;
    } else if (app->settings_open || *buffer_row == TITLE_ITEMS) {
        haikyu_port_restore_background();
    } else if (*buffer_row == app->title_row) {
        return;
    } else {
        /* 테두리는 둥근 사각형 경로 바깥까지 그려진다. */
        haikyu_port_restore_background_region(ctx, rect(
            TITLE_ITEM_LEFT - OUTLINE_WIDTH, title_item_y[*buffer_row] - TITLE_ITEM_TOP_OFFSET - OUTLINE_WIDTH,
            TITLE_ITEM_WIDTH + 2 * OUTLINE_WIDTH, TITLE_ITEM_HEIGHT + 2 * OUTLINE_WIDTH));
    }

    if (app->settings_open) {
        *buffer_row = TITLE_ITEMS;
        return;
    }
    if (*buffer_row == TITLE_ITEMS) {
        box(ctx, "#00000073", HAIKYU_VIEW_WIDTH / 2 - 200, 374, 400, 22);
        label(ctx, "↑↓ 선택    A 확인    B 나가기    M 설정", light, "14px sans-serif", "center",
              HAIKYU_VIEW_WIDTH / 2, 385);
    }
    outline(ctx, "#00e8ff", TITLE_ITEM_LEFT, title_item_y[app->title_row] - TITLE_ITEM_TOP_OFFSET,
            TITLE_ITEM_WIDTH, TITLE_ITEM_HEIGHT, 6);
    *buffer_row = app->title_row;
}

static void draw_selection_stats(haikyu_canvas_context *ctx, const struct haikyu_character *character, int x, int y)
{
    static const char *const serve_names[] = {"언더", "오버", "점프"};
    static const char *const serve_colors[] = {"#44aa66", "#4488cc", "#cc4444"};
    static const char *const stat_names[] = {"속도", "파워", "체력", "체격"};
    static const char *const stat_colors[] = {"#44aaff", "#ff6644", "#44dd88", "#aa66ff"};
    const unsigned tiers[] = {
        character->speed < HAIKYU_PX(5) ? 1 : character->speed > HAIKYU_PX(5) ? 3 : 2,
        character->power < HAIKYU_NUMBER_ONE ? 1 : character->power > HAIKYU_NUMBER_ONE ? 3 : 2,
        character->stamina < HAIKYU_PX(120) ? 1 : character->stamina > HAIKYU_PX(120) ? 3 : 2,
        character->physique < HAIKYU_NUMBER_ONE ? 1 : character->physique > HAIKYU_NUMBER_ONE ? 3 : 2,
    };
    int badge_x = x;
    for (unsigned i = 0; i < sizeof serve_names / sizeof *serve_names; ++i) {
        if (!(character->serves & (1u << i)))
            continue;
        box(ctx, serve_colors[i], badge_x, y, 32, 14);
        label(ctx, serve_names[i], light, "11px sans-serif", "center", badge_x + 16, y + 7);
        badge_x += 36;
    }
    for (unsigned i = 0; i < sizeof tiers / sizeof *tiers; ++i) {
        int bar_y = y + 22 + (int)i * 11;
        enum { BAR_X = 22, BAR_WIDTH = 82, BAR_HEIGHT = 5 };
        box(ctx, "#ffffff26", x + BAR_X, bar_y, BAR_WIDTH, BAR_HEIGHT);
        box(ctx, stat_colors[i], x + BAR_X, bar_y, BAR_WIDTH * tiers[i] / 3, BAR_HEIGHT);
        label(ctx, stat_names[i], muted, "9px sans-serif", "left", x, bar_y + BAR_HEIGHT / 2);
    }
}

static int selection_card_x(unsigned character)
{
    return CARDS_X + (int)character * (CARD_WIDTH + CARD_GAP);
}

static void draw_selection_background(const struct app *app, haikyu_canvas_context *ctx)
{
    enum { FLOOR_Y = HAIKYU_VIEW_HEIGHT * 68 / 100 };
    int center = HAIKYU_VIEW_WIDTH / 2;
    haikyu_canvas_gradient *wall = haikyu_canvas_create_linear_gradient(ctx, 0, 0, 0, HAIKYU_PX(FLOOR_Y));
    if (wall) {
        haikyu_canvas_gradient_add_color_stop(wall, 0, "#0e1b3a");
        haikyu_canvas_gradient_add_color_stop(wall, HAIKYU_NUMBER_ONE, "#1e3560");
        haikyu_canvas_set_fill_style(ctx, (struct haikyu_paint){.kind = HAIKYU_PAINT_GRADIENT, .value.gradient = wall});
        haikyu_canvas_fill_rect(ctx, rect(0, 0, HAIKYU_VIEW_WIDTH, FLOOR_Y));
        haikyu_canvas_gradient_destroy(wall);
    } else {
        box(ctx, "#1e3560", 0, 0, HAIKYU_VIEW_WIDTH, FLOOR_Y);
    }
    box(ctx, "#7c4e14", 0, FLOOR_Y, HAIKYU_VIEW_WIDTH, HAIKYU_VIEW_HEIGHT - FLOOR_Y);
    for (int y = FLOOR_Y + 6; y < HAIKYU_VIEW_HEIGHT; y += 9)
        box(ctx, "#0000002e", 0, y, HAIKYU_VIEW_WIDTH, 1);
    box(ctx, "#e85c00", 0, FLOOR_Y - 14, HAIKYU_VIEW_WIDTH, 9);
    box(ctx, "#f5c000", 0, FLOOR_Y - 5, HAIKYU_VIEW_WIDTH, 5);
    box(ctx, "#ffffff80", 0, FLOOR_Y, HAIKYU_VIEW_WIDTH, 2);
    box(ctx, "#ff780033", 0, 0, 14, FLOOR_Y);
    box(ctx, "#ff780033", HAIKYU_VIEW_WIDTH - 14, 0, 14, FLOOR_Y);
    label(ctx, "캐릭터 선택", accent, "28px sans-serif", "center", center, 36);
    char hints[128];
    unsigned human_players = app->local_match ? HAIKYU_PLAYER_COUNT : 1;
    for (unsigned side = 0; side < human_players; ++side) {
        const enum haikyu_panel_key *keys = app->settings.controls[side].keys;
        sprintf(hints, "%uP %s/%s 이동 · %s 확정 · %s 취소", side + 1,
                haikyu_panel_label(keys[CONTROL_LEFT]), haikyu_panel_label(keys[CONTROL_RIGHT]),
                haikyu_panel_label(keys[CONTROL_ATTACK]), haikyu_panel_label(selection_cancel_key(app, side)));
        label(ctx, hints, muted, "14px sans-serif", "center", center, 65 + (int)side * 20);
    }
    for (unsigned i = 0; i < HAIKYU_CHARACTER_COUNT; ++i) {
        const struct haikyu_sprite_frame *frame = app->frames[i];
        int x = selection_card_x(i);
        box(ctx, "#0f1e40", x, CARDS_Y, CARD_WIDTH, CARD_HEIGHT);
        haikyu_canvas_draw_image_region(ctx, (struct haikyu_image_source){
            .kind = HAIKYU_IMAGE_BITMAP, .value.bitmap = frame->image,
        }, frame->source, rect(x + 4, CARDS_Y + 8, CARD_WIDTH - 8, CARD_WIDTH - 8));
        label(ctx, haikyu_characters[i].name, light, "14px sans-serif", "center",
              x + CARD_WIDTH / 2, CARDS_Y + CARD_WIDTH + 6);
        draw_selection_stats(ctx, &haikyu_characters[i], x + 8, CARDS_Y + CARD_WIDTH + 20);
    }
    if (!app->local_match) {
        sprintf(hints, "AI 상대  %s (랜덤)", haikyu_characters[app->character[HAIKYU_PLAYER_RIGHT]].name);
        label(ctx, hints, light, "14px sans-serif", "center", center, 390);
    }
}

static unsigned selection_markers(const struct app *app, unsigned character)
{
    unsigned markers = 0;
    if (character == app->character[HAIKYU_PLAYER_LEFT]) {
        markers |= CARD_LEFT;
        if (app->selection_ready & (1u << HAIKYU_PLAYER_LEFT))
            markers |= CARD_LEFT_READY;
    }
    if (app->local_match && character == app->character[HAIKYU_PLAYER_RIGHT]) {
        markers |= CARD_RIGHT;
        if (app->selection_ready & (1u << HAIKYU_PLAYER_RIGHT))
            markers |= CARD_RIGHT_READY;
    }
    return markers;
}

static void draw_card_markers(haikyu_canvas_context *ctx, int x, unsigned markers)
{
    if (markers & CARD_LEFT) {
        bool ready = markers & CARD_LEFT_READY;
        const char *color = ready ? "#44aaff" : "#88ccff";
        outline(ctx, color, x, CARDS_Y, CARD_WIDTH, CARD_HEIGHT, 8);
        label(ctx, ready ? "1P ✓" : "1P", color, "14px sans-serif", "center", x + CARD_WIDTH / 2, CARDS_Y - CARD_MARKER_GAP);
    }
    if (markers & CARD_RIGHT) {
        bool ready = markers & CARD_RIGHT_READY;
        const char *color = ready ? "#ff8800" : "#ffbb44";
        int inset = markers & CARD_LEFT ? 3 : 0;
        outline(ctx, color, x + inset, CARDS_Y + inset, CARD_WIDTH - 2 * inset, CARD_HEIGHT - 2 * inset, 6);
        label(ctx, ready ? "2P ✓" : "2P", color, "14px sans-serif", "center",
              x + CARD_WIDTH / 2, CARDS_Y + CARD_HEIGHT + CARD_MARKER_GAP);
    }
}

static void draw_selection(struct app *app, haikyu_canvas_context *ctx)
{
    struct selection_buffer *buffer = &app->selection_buffers[haikyu_port_draw_buffer_index()];
    if (!app->background_cached) {
        draw_selection_background(app, ctx);
        app->background_cached = haikyu_port_capture_background();
        for (unsigned i = 0; i < HAIKYU_FRAME_BUFFER_COUNT; ++i)
            app->selection_buffers[i].valid = false;
    } else if (!buffer->valid) {
        haikyu_port_restore_background();
    }

    for (unsigned i = 0; i < HAIKYU_CHARACTER_COUNT; ++i) {
        unsigned markers = selection_markers(app, i);
        if (buffer->valid && buffer->markers[i] == markers)
            continue;
        int x = selection_card_x(i);
        if (buffer->valid && buffer->markers[i]) {
            /* 카드 바깥의 테두리와 위아래 플레이어 표시까지 복원한다. */
            enum { MARKER_MARGIN = 2 * CARD_MARKER_GAP };
            haikyu_port_restore_background_region(ctx, rect(x - OUTLINE_WIDTH, CARDS_Y - MARKER_MARGIN,
                CARD_WIDTH + 2 * OUTLINE_WIDTH, CARD_HEIGHT + 2 * MARKER_MARGIN));
        }
        draw_card_markers(ctx, x, markers);
        buffer->markers[i] = markers;
    }
    bool ready = app->selection_ready == ALL_PLAYERS_READY;
    if (!buffer->valid || buffer->ready != ready) {
        if (ready) {
            char hints[80];
            const enum haikyu_panel_key left = app->settings.controls[HAIKYU_PLAYER_LEFT].keys[CONTROL_ATTACK];
            const enum haikyu_panel_key right = app->settings.controls[HAIKYU_PLAYER_RIGHT].keys[CONTROL_ATTACK];
            sprintf(hints, "%s%s%s 시작    M 설정    P 타이틀", haikyu_panel_label(left),
                    app->local_match ? "/" : "", app->local_match ? haikyu_panel_label(right) : "");
            footer(ctx, hints);
        } else {
            footer(ctx, "M 설정    P 타이틀");
        }
    }
    buffer->ready = ready;
    buffer->valid = !app->settings_open;
}

static void format_technique_binding(char *text, const struct haikyu_controls *controls,
                                     enum haikyu_technique technique, unsigned binding, bool show_double_tap_label)
{
    if (binding == TECHNIQUE_BINDING_DOUBLE_TAP) {
        enum haikyu_control direction = haikyu_tap_directions[technique];
        const char *key = haikyu_panel_label(controls->keys[direction]);
        sprintf(text, "%s%s%s", key, key, show_double_tap_label ? "(더블탭)" : "");
    } else {
        sprintf(text, "%s+%s", haikyu_panel_label(controls->keys[CONTROL_SPECIAL]),
                haikyu_panel_label(controls->keys[binding]));
    }
}

static void draw_match_controls(const struct app *app, haikyu_canvas_context *ctx)
{
    unsigned humans = app->local_match ? HAIKYU_PLAYER_COUNT : 1;
    int height = app->local_match ? HAIKYU_FLOOR_OFFSET : 34;
    int top = HAIKYU_VIEW_HEIGHT - height;
    box(ctx, "#141a2ce0", 0, top, HAIKYU_VIEW_WIDTH, height);
    for (unsigned side = 0; side < humans; ++side) {
        char hint[150];
        const struct haikyu_controls *controls = &app->settings.controls[side];
        const enum haikyu_panel_key *keys = controls->keys;
        int y = app->local_match ? top + 16 + (int)side * 26 : top + height / 2;
        const char *tint = side == HAIKYU_PLAYER_LEFT ? light : "#86c9ff";
        sprintf(hint, "%uP   %s/%s 이동   %s 점프   %s 리시브   %s 서브·스파이크", side + 1,
                haikyu_panel_label(keys[CONTROL_LEFT]), haikyu_panel_label(keys[CONTROL_RIGHT]),
                haikyu_panel_label(keys[CONTROL_UP]), haikyu_panel_label(keys[CONTROL_DOWN]),
                haikyu_panel_label(keys[CONTROL_ATTACK]));
        label(ctx, hint, tint, "14px sans-serif", "left", 18, y);

        char bindings[TECHNIQUE_COUNT][24];
        for (enum haikyu_technique technique = TECHNIQUE_DIVE_LEFT; technique < TECHNIQUE_COUNT; ++technique)
            format_technique_binding(bindings[technique], controls, technique,
                                     technique_binding(controls, technique), false);
        sprintf(hint, "%s / %s 다이빙 · %s 블로킹",
                bindings[TECHNIQUE_DIVE_LEFT], bindings[TECHNIQUE_DIVE_RIGHT], bindings[TECHNIQUE_BLOCK]);
        label(ctx, hint, tint, "14px sans-serif", "left", 385, y);
    }
}

static void draw_serve_hint(const struct app *app, haikyu_canvas_context *ctx)
{
    const struct haikyu_match *match = &app->match;
    if (match->phase != HAIKYU_SERVE_READY && match->phase != HAIKYU_SERVE_TOSS)
        return;
    enum haikyu_player server = match->server;
    const char *action = match->phase == HAIKYU_SERVE_READY ? "토스" : "서브";
    char hint[64];
    const char *text = "상대 서브";
    if (app->local_match || server == HAIKYU_PLAYER_LEFT) {
        const char *key = haikyu_panel_label(app->settings.controls[server].keys[CONTROL_ATTACK]);
        sprintf(hint, "%uP 서브  —  %s %s", (unsigned)server + 1, key, action);
        text = hint;
    }
    int center = HAIKYU_VIEW_WIDTH / 2;
    int y = HAIKYU_VIEW_HEIGHT * 22 / 100 + 66;
    box(ctx, "#00000099", center - 160, y - 22, 320, 44);
    label(ctx, text, light, "18px sans-serif", "center", center, y);
}

static void draw_pause_menu(const struct app *app, haikyu_canvas_context *ctx)
{
    const char *const rows[PAUSE_ITEMS] = {
        [PAUSE_RESUME] = "계속하기", [PAUSE_SETTINGS] = "설정", [PAUSE_TITLE] = "타이틀로 나가기",
    };
    box(ctx, "#0000008c", 0, 0, HAIKYU_VIEW_WIDTH, HAIKYU_VIEW_HEIGHT);
    box(ctx, "#141a2cf3", 220, 108, 360, 234);
    label(ctx, "일시정지", light, "28px sans-serif", "center", 400, 142);
    for (unsigned i = 0; i < PAUSE_ITEMS; ++i) {
        int y = 186 + (int)i * 38;
        bool selected = i == app->pause_row;
        if (selected)
            box(ctx, "#364363", 252, y - 16, 296, 32);
        label(ctx, rows[i], selected ? accent : light, "20px sans-serif", "center", 400, y);
    }
    label(ctx, "↑↓ 선택    A 확인    B / M 닫기", muted, "16px sans-serif", "center", 400, 312);
}

static void draw_score_row(haikyu_canvas_context *ctx, const unsigned values[HAIKYU_PLAYER_COUNT],
                          const char *separator, const char *font, int y)
{
    char number[16];
    int center = HAIKYU_VIEW_WIDTH / 2;
    enum { SCORE_GAP = 20 };
    sprintf(number, "%u", values[HAIKYU_PLAYER_LEFT]);
    label(ctx, number, light, font, "right", center - SCORE_GAP, y);
    label(ctx, separator, light, font, "center", center, y);
    sprintf(number, "%u", values[HAIKYU_PLAYER_RIGHT]);
    label(ctx, number, light, font, "left", center + SCORE_GAP, y);
}

static void draw_match(struct app *app, haikyu_canvas_context *ctx)
{
    const struct haikyu_match *match = &app->match;
    if (!app->background_cached) {
        haikyu_renderer_clear(&app->renderer);
        haikyu_renderer_draw_layer(&app->renderer, &match->game.scene, HAIKYU_LAYER_BACKGROUND);
        app->background_cached = haikyu_port_capture_background();
    } else {
        haikyu_port_restore_background();
    }
    haikyu_renderer_draw_layer(&app->renderer, &match->game.scene, HAIKYU_LAYER_ENTITY);
    int center = HAIKYU_VIEW_WIDTH / 2;
    for (unsigned side = 0; side < HAIKYU_PLAYER_COUNT; ++side) {
        const struct haikyu_entity *player = haikyu_match_player(&app->match, side);
        int x = player->state.position.x / HAIKYU_NUMBER_ONE;
        int y = HAIKYU_VIEW_HEIGHT - HAIKYU_FLOOR_OFFSET -
                (player->state.position.y + player->definition->size.y) / HAIKYU_NUMBER_ONE - 8;
        enum { BAR_WIDTH = 48, BAR_HEIGHT = 5 };
        haikyu_number stamina = haikyu_ratio(match->players[side].stamina, match->characters[side]->stamina);
        int filled = stamina * BAR_WIDTH / HAIKYU_NUMBER_ONE;
        const char *stamina_color = stamina > HAIKYU_FIXED(1, 2) ? "#44dd44" :
                                    stamina > HAIKYU_FIXED(1, 4) ? "#dddd22" : "#dd4444";
        box(ctx, "#00000080", x - BAR_WIDTH / 2, y, BAR_WIDTH, BAR_HEIGHT);
        box(ctx, stamina_color, x - BAR_WIDTH / 2, y, filled, BAR_HEIGHT);
    }
    box(ctx, "#00000073", center - 80, 4, 160, 49);
    draw_score_row(ctx, match->score, ":", "30px sans-serif", 23);
    label(ctx, "세트", muted, "13px sans-serif", "left", center - 72, 45);
    draw_score_row(ctx, match->sets, "-", "13px sans-serif", 45);
    label(ctx, "M — 일시정지", light, "12px sans-serif", "left", 8, 14);
    if (!app->local_match) {
        static const char *const profiles[] = {
            [HAIKYU_BOT_ATTACK] = "AI: 공격형", [HAIKYU_BOT_DEFENSE] = "AI: 수비형", [HAIKYU_BOT_RALLY] = "AI: 랠리형",
        };
        label(ctx, profiles[match->characters[HAIKYU_PLAYER_RIGHT]->bot], light, "12px sans-serif", "right",
              HAIKYU_VIEW_WIDTH - 8, 14);
    }
    draw_serve_hint(app, ctx);
    draw_match_controls(app, ctx);
    if (app->paused && !app->settings_open) {
        draw_pause_menu(app, ctx);
    } else if (app->screen == RESULT_SCREEN) {
        box(ctx, "#00000099", 0, 0, HAIKYU_VIEW_WIDTH, HAIKYU_VIEW_HEIGHT);
        bool left_won = match->sets[HAIKYU_PLAYER_LEFT] == HAIKYU_SETS_TO_WIN;
        label(ctx, left_won ? "1P 승리!" : "2P 승리!", light, "52px sans-serif", "center", center, 201);
        draw_score_row(ctx, match->sets, "-", "24px sans-serif", 255);
        label(ctx, "A / B 타이틀로    M 설정", muted, "14px sans-serif", "center", center, 297);
    }
}

static void draw_settings(const struct app *app, haikyu_canvas_context *ctx)
{
    const char *const rows[SETTINGS_ROWS] = {
        [SETTINGS_MUSIC] = "배경음악", [SETTINGS_SOUND] = "효과음",
        [SETTINGS_FIRST_BINDING + CONTROL_UP] = "점프",
        [SETTINGS_FIRST_BINDING + CONTROL_LEFT] = "이동 왼쪽",
        [SETTINGS_FIRST_BINDING + CONTROL_RIGHT] = "이동 오른쪽",
        [SETTINGS_FIRST_BINDING + CONTROL_DOWN] = "리시브",
        [SETTINGS_FIRST_BINDING + CONTROL_ATTACK] = "서브·스파이크",
        [SETTINGS_FIRST_BINDING + CONTROL_SPECIAL] = "기술 조합 키",
        [SETTINGS_FIRST_TECHNIQUE + TECHNIQUE_DIVE_LEFT] = "다이빙 왼쪽",
        [SETTINGS_FIRST_TECHNIQUE + TECHNIQUE_DIVE_RIGHT] = "다이빙 오른쪽",
        [SETTINGS_FIRST_TECHNIQUE + TECHNIQUE_BLOCK] = "블로킹",
        [SETTINGS_RESET] = "조작 기본값 복원",
    };
    const int column[HAIKYU_PLAYER_COUNT] = {350, 580};
    enum { COLUMN_WIDTH = 205, ROW_HEIGHT = 27 };
    box(ctx, "#050a19f2", 0, 0, HAIKYU_VIEW_WIDTH, HAIKYU_VIEW_HEIGHT);
    label(ctx, "조작·음향 설정", accent, "22px sans-serif", "center", HAIKYU_VIEW_WIDTH / 2, 22);
    for (unsigned i = 0; i < SETTINGS_ROWS; ++i) {
        int y = 58 + (int)i * ROW_HEIGHT;
        if (i >= SETTINGS_FIRST_BINDING)
            y += ROW_HEIGHT;
        bool selected = i == app->settings_row;
        if (i < SETTINGS_FIRST_BINDING) {
            if (selected)
                box(ctx, "#364363", 140, y - 12, 555, 24);
            label(ctx, rows[i], selected ? accent : light, "16px sans-serif", "left", 158, y);
            enum { TRACK_X = 350, TRACK_WIDTH = 233, TRACK_HEIGHT = 6, THUMB_WIDTH = 8 };
            int volume = app->settings.volume[i];
            int fill = volume * TRACK_WIDTH / VOLUME_MAX;
            const char *slider = selected ? accent : light;
            box(ctx, "#65718b", TRACK_X, y - TRACK_HEIGHT / 2, TRACK_WIDTH, TRACK_HEIGHT);
            if (fill)
                box(ctx, slider, TRACK_X, y - TRACK_HEIGHT / 2, fill, TRACK_HEIGHT);
            box(ctx, slider, TRACK_X + fill - THUMB_WIDTH / 2, y - 7, THUMB_WIDTH, 14);
            char percent[8];
            sprintf(percent, "%d%%", volume);
            label(ctx, percent, selected ? accent : muted, "16px sans-serif", "right", 676, y);
        } else if (i < SETTINGS_RESET) {
            label(ctx, rows[i], selected ? accent : light, "15px sans-serif", "right", 226, y);
            for (unsigned side = 0; side < HAIKYU_PLAYER_COUNT; ++side) {
                bool focused = selected && side == (unsigned)app->settings_player;
                const struct haikyu_controls *controls = &app->settings.controls[side];
                char binding_text[64];
                if (i < SETTINGS_FIRST_TECHNIQUE) {
                    enum haikyu_panel_key key = controls->keys[i - SETTINGS_FIRST_BINDING];
                    if (focused && app->binding) {
                        key = haikyu_default_controls[side].keys[app->binding_pad];
                        sprintf(binding_text, "← %s →", haikyu_panel_label(key));
                    } else {
                        sprintf(binding_text, "%s", haikyu_panel_label(key));
                    }
                } else {
                    unsigned technique = i - SETTINGS_FIRST_TECHNIQUE;
                    unsigned binding = focused && app->binding ? app->binding_pad : technique_binding(controls, technique);
                    char technique_text[24];
                    format_technique_binding(technique_text, controls, technique, binding, true);
                    if (focused && app->binding)
                        sprintf(binding_text, "← %s →", technique_text);
                    else
                        sprintf(binding_text, "%s", technique_text);
                }
                box(ctx, focused ? "#364363" : "#ffffff0a", column[side] - COLUMN_WIDTH / 2, y - 11, COLUMN_WIDTH, 22);
                label(ctx, binding_text, focused ? accent : light, "14px sans-serif", "center", column[side], y);
            }
        } else {
            if (selected)
                box(ctx, "#364363", 275, y - 12, 250, 24);
            label(ctx, rows[i], selected ? accent : muted, "16px sans-serif", "center", HAIKYU_VIEW_WIDTH / 2, y);
        }
    }
    label(ctx, "1P", "#88ccff", "15px sans-serif", "center", column[HAIKYU_PLAYER_LEFT], 111);
    label(ctx, "2P", "#ffbb44", "15px sans-serif", "center", column[HAIKYU_PLAYER_RIGHT], 111);
    if (app->volume_save_failed)
        label(ctx, "음량을 저장하지 못했습니다.", "#ffb59f", "13px sans-serif", "left", 15, 410);
    const char *hint = app->binding ? "←→ 입력 선택    A 적용    B / M 취소" :
                       app->settings_row < SETTINGS_FIRST_BINDING ? "↑↓ 선택    ←→ 음량    B / M 닫기" :
                       app->settings_row >= SETTINGS_FIRST_TECHNIQUE && app->settings_row < SETTINGS_RESET ?
                       "↑↓ 선택    ←→ 플레이어    A 발동 방식 변경    B / M 닫기" :
                       "↑↓ 선택    ←→ 플레이어    A 변경    B / M 닫기";
    label(ctx, hint, muted, "15px sans-serif", "center", HAIKYU_VIEW_WIDTH / 2, 428);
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
    else if (app->screen == TITLE_SCREEN)
        draw_title(app, ctx);
    else
        draw_loading(app, ctx);
    if (app->settings_open)
        draw_settings(app, ctx);
    haikyu_port_present();
}

int main(void)
{
    struct app app = {.screen = LOADING, .dirty = true, .character = {HINATA, KAGEYAMA}};
    if (!haikyu_port_init())
        return 1;
    if (!haikyu_renderer_init(&app.renderer, haikyu_document_get_element_by_id("gameCanvas"), app.assets, IMAGE_COUNT)) {
        haikyu_port_shutdown();
        return 1;
    }
    haikyu_effector_init(&app.effector);
    app.settings = load_settings();
    apply_settings(&app);
    haikyu_effector_resume(&app.effector);
    reset_game_input(&app);
    haikyu_add_event_listener(HAIKYU_WINDOW, HAIKYU_KEYDOWN, key_event, &app, false);
    haikyu_add_event_listener(HAIKYU_WINDOW, HAIKYU_KEYUP, key_event, &app, false);
    haikyu_add_event_listener(HAIKYU_WINDOW, HAIKYU_POINTERDOWN, pointer_event, &app, false);
    haikyu_add_event_listener(HAIKYU_WINDOW, HAIKYU_RESIZE, app_resize, &app, false);
    haikyu_frame_start(&app.driver, app_tick, app_draw, &app);
    load_next(&app);
    haikyu_port_run();

    if (app.volume_save_at)
        save_volume_settings(&app);
    haikyu_frame_stop(&app.driver);
    haikyu_remove_event_listener(HAIKYU_WINDOW, HAIKYU_KEYDOWN, key_event, &app);
    haikyu_remove_event_listener(HAIKYU_WINDOW, HAIKYU_KEYUP, key_event, &app);
    haikyu_remove_event_listener(HAIKYU_WINDOW, HAIKYU_POINTERDOWN, pointer_event, &app);
    haikyu_remove_event_listener(HAIKYU_WINDOW, HAIKYU_RESIZE, app_resize, &app);
    haikyu_renderer_destroy(&app.renderer);
    haikyu_port_release_background();
    haikyu_effector_destroy(&app.effector);
    for (unsigned i = 0; i < HAIKYU_SOUND_COUNT; ++i)
        haikyu_audio_buffer_destroy(app.sounds[i]);
    for (unsigned i = 0; i < IMAGE_COUNT; ++i)
        haikyu_image_bitmap_destroy(app.images[i]);
    haikyu_port_shutdown();
    return 0;
}
