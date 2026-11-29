#include "app.h"

#include "platform.h"

enum { FRAME_INTERVAL_MS = 20, MICROS_PER_MS = 1000 };

typedef struct {
    direction_t direction;
    unsigned buttons;
    bool close_requested;
} input_t;

static input_t read_input(void)
{
    static unsigned previous_buttons;
    static bool stick_held;
    const controls_t controls = platform_poll();
    input_t input = {STILL, controls.buttons & ~previous_buttons, controls.close_requested};
    previous_buttons = controls.buttons;

    const int x = controls.x;
    const int y = controls.y;
    if (x == 0 && y == 0) stick_held = false;
    if (!stick_held && ((x != 0) != (y != 0))) {
        if (x < 0) input.direction = LEFT;
        if (x > 0) input.direction = RIGHT;
        if (y < 0) input.direction = UP;
        if (y > 0) input.direction = DOWN;
        stick_held = true;
    }
    return input;
}

static uint64_t elapsed_at(const app_t* app, uint64_t now_ms)
{
    return app->elapsed_ms + (app->screen == PLAYING ? now_ms - app->resumed_ms : 0);
}

static void start_round(app_t* app)
{
    const uint64_t now = platform_clock_us();
    game_start(&app->game, (uint32_t)(now ^ (now >> 32)));
    app->elapsed_ms = 0;
    app->resumed_ms = now / MICROS_PER_MS;
    app->round_active = true;
    app->screen = PLAYING;
}

static void finish_round(app_t* app)
{
    if (app->round_active) {
        records_add_tile(&app->records, tile_value(app->game.peak));
        app->round_active = false;
    }
    app->save_error = !records_save(&app->records);
}

static void show_title(app_t* app)
{
    finish_round(app);
    app->screen = TITLE;
    app->selection = START_GAME;
}

static bool play_input(app_t* app, input_t input, uint64_t now_ms)
{
    if (input.buttons & BUTTON_P) {
        app->elapsed_ms = elapsed_at(app, now_ms);
        app->screen = PAUSED;
        app->selection = RESUME_GAME;
        return true;
    }

    const uint8_t previous_peak = app->game.peak;
    if (!game_move(&app->game, input.direction)) return false;
    records_update_best(&app->records, app->game.score);

    const bool reached = previous_peak < GOAL_POWER && app->game.peak >= GOAL_POWER;
    const bool ended = !game_can_move(&app->game);
    if (reached || ended) {
        app->elapsed_ms = elapsed_at(app, now_ms);
        app->screen = reached ? REACHED_GOAL : GAME_OVER;
        if (reached) records_add_time(&app->records, app->elapsed_ms);
        if (ended) finish_round(app);
        else app->save_error = !records_save(&app->records);
    }
    return true;
}

static bool move_selection(app_t* app, direction_t direction, int count)
{
    if (direction == UP) app->selection = (app->selection + count - 1) % count;
    else if (direction == DOWN) app->selection = (app->selection + 1) % count;
    else return false;
    return true;
}

static void resume_round(app_t* app, uint64_t now_ms)
{
    app->resumed_ms = now_ms;
    app->screen = PLAYING;
}

static bool handle_input(app_t* app, input_t input, uint64_t now_ms)
{
    const bool confirm = (input.buttons & BUTTON_A) != 0;
    const bool back = (input.buttons & BUTTON_B) != 0;
    switch (app->screen) {
    case TITLE:
        if (confirm) {
            start_round(app);
            return true;
        }
        if (input.direction == LEFT || input.direction == RIGHT) {
            app->show_tiles = !app->show_tiles;
            return true;
        }
        return move_selection(app, input.direction, TITLE_ITEM_COUNT);
    case PLAYING:
        return play_input(app, input, now_ms);
    case PAUSED:
        if (back || (input.buttons & BUTTON_P) || (confirm && app->selection == RESUME_GAME)) {
            resume_round(app, now_ms);
            return true;
        }
        if (confirm) {
            app->screen = app->selection == NEW_GAME ? CONFIRM_NEW : CONFIRM_TITLE;
            return true;
        }
        return move_selection(app, input.direction, PAUSE_ITEM_COUNT);
    case CONFIRM_NEW:
    case CONFIRM_TITLE:
        if (back) app->screen = PAUSED;
        else if (confirm && app->screen == CONFIRM_NEW) {
            finish_round(app);
            start_round(app);
        } else if (confirm) show_title(app);
        else return false;
        return true;
    case REACHED_GOAL:
    case GAME_OVER:
        if (back) show_title(app);
        else if (confirm && app->round_active) resume_round(app, now_ms);
        else if (confirm) start_round(app);
        else return false;
        return true;
    }
    return false;
}

void game_run(void)
{
    app_t app = {0};
    records_load(&app.records);
    // 실행 메뉴에서 누른 A와 스틱 입력이 타이틀에 이어지지 않게 한다.
    read_input();
    display(&app, 0);

    uint64_t last_frame_ms = platform_clock_us() / MICROS_PER_MS;
    uint64_t shown_second = 0;
    bool redraw = false;
    for (;;) {
        const input_t input = read_input();
        const bool exit_selected = app.screen == TITLE && app.selection == EXIT_GAME &&
                                   (input.buttons & BUTTON_A);
        if (input.close_requested || exit_selected) break;

        const uint64_t now_ms = platform_clock_us() / MICROS_PER_MS;
        redraw |= handle_input(&app, input, now_ms);
        const uint64_t elapsed = elapsed_at(&app, platform_clock_us() / MICROS_PER_MS);
        if (app.screen == PLAYING && elapsed / MS_PER_SECOND != shown_second) redraw = true;
        if (redraw && now_ms - last_frame_ms >= FRAME_INTERVAL_MS) {
            display(&app, elapsed);
            last_frame_ms = platform_clock_us() / MICROS_PER_MS;
            shown_second = elapsed / MS_PER_SECOND;
            redraw = false;
        }
    }
    finish_round(&app);
}
