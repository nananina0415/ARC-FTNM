#include "app.h"
#include "bgm.h"
#include "platform.h"

#include <string.h>

enum {
    FRAME_MS = 16, MS_PER_SECOND = 1000, US_PER_MS = 1000, QUEUE_SLIDE_MS = 125,
    BGM_VOLUME_STEP = 5,
    STICK_LEFT = BUTTON_X << 1, STICK_RIGHT = STICK_LEFT << 1,
    STICK_UP = STICK_RIGHT << 1, STICK_DOWN = STICK_UP << 1,
    FIRST_STICK_REPEAT_MS = 170, SIDE_REPEAT_MS = 65, MENU_REPEAT_MS = 90
};

typedef struct {
    unsigned control;
    unsigned delay_ms, interval_ms;
} RepeatTiming;

static const RepeatTiming repeat_timing[] = {
    {STICK_LEFT, FIRST_STICK_REPEAT_MS, SIDE_REPEAT_MS},
    {STICK_RIGHT, FIRST_STICK_REPEAT_MS, SIDE_REPEAT_MS},
    {STICK_UP, FIRST_STICK_REPEAT_MS, MENU_REPEAT_MS},
    {STICK_DOWN, 45, 45},
    {BUTTON_A, 220, 110},
    {BUTTON_B, 220, 110},
    {BUTTON_W, 220, 150},
    {BUTTON_X, 220, 110}
};

typedef struct {
    unsigned held, locked;
    uint64_t repeat_at[sizeof repeat_timing / sizeof repeat_timing[0]];
} InputState;

typedef struct {
    int horizontal, vertical;
    unsigned pressed, actions;
    bool close;
    char text[INPUT_TEXT_BYTES];
} Input;

static Input read_input(InputState *state, Screen screen, uint64_t now_ms)
{
    const controls_t raw = platform_poll();
    unsigned held = raw.buttons;
    if (raw.x < 0) held |= STICK_LEFT;
    if (raw.x > 0) held |= STICK_RIGHT;
    if (raw.y < 0) held |= STICK_UP;
    if (raw.y > 0) held |= STICK_DOWN;
    state->locked &= held;
    const unsigned active = held & ~state->locked;
    const unsigned pressed = active & ~state->held;
    state->held = held;

    unsigned actions = pressed;
    for (unsigned i = 0; i < sizeof repeat_timing / sizeof repeat_timing[0]; ++i) {
        const RepeatTiming timing = repeat_timing[i];
        if (!(active & timing.control)) continue;
        const bool menu_stick = screen != PLAYING && timing.control >= STICK_LEFT;
        if (pressed & timing.control) {
            state->repeat_at[i] = now_ms + (menu_stick ? FIRST_STICK_REPEAT_MS : timing.delay_ms);
        } else if (now_ms >= state->repeat_at[i]) {
            actions |= timing.control;
            state->repeat_at[i] = now_ms + (menu_stick ? MENU_REPEAT_MS : timing.interval_ms);
        }
    }

    Input input = {
        .horizontal = !!(actions & STICK_RIGHT) - !!(actions & STICK_LEFT),
        .vertical = !!(actions & STICK_DOWN) - !!(actions & STICK_UP),
        .pressed = pressed,
        .actions = actions,
        .close = raw.close_requested
    };
    memcpy(input.text, raw.text, sizeof input.text);
    return input;
}

static void start_round(App *app, uint64_t now_ms)
{
    const uint64_t seed = platform_clock_us();
    game_start(&app->game, (uint32_t)(seed ^ (seed >> 32)), 0);
    app->elapsed_ms = 0;
    app->resumed_ms = now_ms;
    app->queue_shift_ms = 0;
    app->final_rank = -1;
    app->round_active = true;
    app->restart_bgm = true;
    app->screen = PLAYING;
}

static uint64_t elapsed_at(const App *app, uint64_t now_ms)
{
    if (app->screen == PLAYING && now_ms > app->resumed_ms) {
        return app->elapsed_ms + now_ms - app->resumed_ms;
    }
    return app->elapsed_ms;
}

static void switch_after_round(App *app, Screen next, uint64_t now_ms)
{
    if (next == PLAYING) start_round(app, now_ms);
    else app->screen = next;
    if (next == TITLE) {
        app->selection = TITLE_PLAY;
        app->restart_bgm = !app->game.over;
    }
}

static void finish_round(App *app, Screen next, uint64_t now_ms)
{
    app->round_active = false;
    if (records_rank(&app->records, app->game.score) >= 0) {
        app->name_entry = (NameEntry){.selection = 0};
        app->after_name = next;
        app->screen = ENTER_NAME;
    } else {
        switch_after_round(app, next, now_ms);
    }
}

static bool move_menu(App *app, int direction, int count)
{
    if (direction == 0) return false;
    app->selection = (app->selection + direction + count) % count;
    return true;
}

static bool play(App *app, Input input, uint64_t now_ms)
{
    if (input.pressed & BUTTON_P) {
        app->elapsed_ms = elapsed_at(app, now_ms);
        app->screen = PAUSED;
        app->selection = PAUSE_RESUME;
        return true;
    }

    Game *game = &app->game;
    const uint64_t play_ms = elapsed_at(app, now_ms);
    const unsigned queue_position = game->queue_position;
    bool redraw = false;
    if (input.horizontal) redraw = game_move(game, input.horizontal, play_ms);

    if (input.actions & BUTTON_A) redraw |= game_rotate(game, D270, play_ms);
    else if (input.actions & BUTTON_B) redraw |= game_rotate(game, D90, play_ms);

    if (input.actions & BUTTON_W) {
        game_drop(game, play_ms);
        redraw = true;
    } else if ((input.actions & BUTTON_X) && game_hold(game, play_ms)) {
        redraw = true;
    } else if (input.actions & STICK_DOWN) {
        redraw |= game_soft_drop(game, play_ms);
    }

    if (!game->over) redraw |= game_update(game, play_ms);
    if (queue_position != game->queue_position) app->queue_shift_ms = now_ms;
    if (!game->over) return redraw;

    app->elapsed_ms = elapsed_at(app, now_ms);
    app->restart_bgm = true;
    finish_round(app, GAME_OVER, now_ms);
    return true;
}

static bool edit_name(App *app, const Input *input, uint64_t now_ms)
{
    NameEntry *entry = &app->name_entry;
    bool redraw = name_type(entry, input->text);
    if (input->pressed & BUTTON_X) {
        switch_after_round(app, app->after_name, now_ms);
        return true;
    }
    if (input->pressed & BUTTON_W) {
        if (!name_confirm(entry)) return redraw;
        app->final_rank = records_add(&app->records, app->game.score, entry->value);
        app->save_error = !records_save(&app->records);
        switch_after_round(app, app->after_name, now_ms);
        return true;
    }
    if (input->horizontal || input->vertical) {
        name_move(entry, input->horizontal, input->vertical);
        redraw = true;
    }
    if (input->actions & BUTTON_A) {
        name_choose(entry);
        redraw = true;
    } else if (input->actions & BUTTON_B) {
        name_erase(entry);
        redraw = true;
    }
    return redraw;
}

static bool update(App *app, Input input, uint64_t now_ms)
{
    const bool confirm = (input.pressed & BUTTON_A) != 0;
    const bool back = (input.pressed & BUTTON_B) != 0;
    switch (app->screen) {
    case SETTINGS:
        if (confirm || back) {
            app->screen = app->settings_return;
            return true;
        }
        return input.horizontal && bgm_set_volume(bgm_volume() + input.horizontal * BGM_VOLUME_STEP);
    case TITLE:
        if (confirm && app->selection == TITLE_PLAY) {
            start_round(app, now_ms);
            return true;
        }
        if (confirm && app->selection == TITLE_SETTINGS) {
            app->settings_return = TITLE;
            app->screen = SETTINGS;
            return true;
        }
        return move_menu(app, input.vertical, TITLE_COUNT);
    case PLAYING:
        return play(app, input, now_ms);
    case PAUSED:
        if (back || (input.pressed & BUTTON_P) || (confirm && app->selection == PAUSE_RESUME)) {
            game_resume(&app->game, app->elapsed_ms);
            app->resumed_ms = now_ms;
            app->screen = PLAYING;
        } else if (confirm && app->selection == PAUSE_RESTART) {
            finish_round(app, PLAYING, now_ms);
        } else if (confirm && app->selection == PAUSE_SETTINGS) {
            app->settings_return = PAUSED;
            app->screen = SETTINGS;
        } else if (confirm && app->selection == PAUSE_TITLE) {
            finish_round(app, TITLE, now_ms);
        } else {
            return move_menu(app, input.vertical, PAUSE_COUNT);
        }
        return true;
    case GAME_OVER:
        if (back) switch_after_round(app, TITLE, now_ms);
        else if (confirm) start_round(app, now_ms);
        else return false;
        return true;
    case ENTER_NAME:
        return edit_name(app, &input, now_ms);
    }
    return false;
}

void game_run(void)
{
    App app = {.screen = TITLE};
    InputState controls = {0};
    records_load(&app.records);
    uint64_t frame_ms = platform_clock_us() / US_PER_MS;
    // 실행 메뉴에 사용한 버튼이 눌려 있는 동안 새 입력으로 처리하지 않는다.
    read_input(&controls, app.screen, frame_ms);
    controls.locked = controls.held;
    uint64_t now_us = platform_clock_us();
    bgm_start(now_us);
    bgm_update(now_us);
    display(&app, 0, 0);

    bool redraw = false;
    uint64_t shown_seconds = 0;
    unsigned shown_queue_offset = 0;
    for (;;) {
        now_us = platform_clock_us();
        uint64_t now_ms = now_us / US_PER_MS;
        if (now_ms < frame_ms) now_ms = frame_ms;
        const Input input = read_input(&controls, app.screen, now_ms);
        if (input.close || (app.screen == TITLE &&
                            app.selection == TITLE_EXIT && (input.pressed & BUTTON_A))) {
            break;
        }

        const Screen previous_screen = app.screen;
        redraw |= update(&app, input, now_ms);
        if (previous_screen != app.screen) {
            // 화면을 바꾼 입력은 놓기 전까지 새 화면에 전달하지 않는다.
            controls.locked = controls.held;
            if (previous_screen == ENTER_NAME || app.screen == ENTER_NAME) {
                platform_name_entry(app.screen == ENTER_NAME);
            }
        }
        if (app.restart_bgm) {
            app.restart_bgm = false;
            now_us = platform_clock_us();
            bgm_restart(now_us);
        }
        bgm_update(now_us);
        const uint64_t elapsed_seconds = elapsed_at(&app, now_ms) / MS_PER_SECOND;
        if (app.screen == PLAYING && elapsed_seconds != shown_seconds) redraw = true;
        const uint64_t slide_elapsed = now_ms - app.queue_shift_ms;
        const unsigned queue_offset = app.screen == PLAYING && app.game.queue_position &&
            slide_elapsed < QUEUE_SLIDE_MS ? (unsigned)((QUEUE_SLIDE_MS - slide_elapsed) * 100 / QUEUE_SLIDE_MS) : 0;
        if (shown_queue_offset != queue_offset) redraw = true;
        if (redraw && now_ms - frame_ms >= FRAME_MS) {
            display(&app, elapsed_seconds, queue_offset);
            shown_seconds = elapsed_seconds;
            shown_queue_offset = queue_offset;
            frame_ms = now_ms;
            redraw = false;
        }
    }
    bgm_stop();
    if (app.screen == ENTER_NAME) platform_name_entry(false);
    records_save(&app.records);
}
