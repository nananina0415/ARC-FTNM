#include "display.h"

#include "audio.h"
#include "platform.h"
#include "records.h"

enum {
    JUMP_BUTTONS = BUTTON_A | STICK_UP, DUCK_BUTTONS = BUTTON_B | STICK_DOWN,
    BLINK_INTERVAL_US = 3 * MICROSECONDS_PER_SECOND,
    BLINK_DURATION_US = MICROSECONDS_PER_SECOND / 8
};

void game_run(void)
{
    game_t game = {.runner_x = RUNNER_START_X, .runner_y = RUNNER_GROUND_Y};
    screen_t screen = TITLE;
    uint64_t previous_time = platform_clock_us(), title_since = previous_time;
    uint64_t crashed_at = 0, frame_time = 0;
    records_t records;
    records_load(&records);
    uint32_t held = platform_poll();
    bool blink = false;
    bool redraw_pending = !platform_frame_ready();
    if (!redraw_pending) draw_game(&game, screen, blink, records.high_score);
    for (;;) {
        const uint32_t current = platform_poll();
        if (current & WINDOW_CLOSE) return;
        const uint32_t pressed = current & ~held, released = held & ~current;
        const uint64_t now = platform_clock_us();
        const screen_t previous = screen;
        bool advanced = false;

        switch (screen) {
        case TITLE:
        case FINISHED:
            if (pressed & BUTTON_B) {
                if (screen == TITLE) return;
                screen = TITLE;
                game = (game_t){.runner_x = RUNNER_START_X, .runner_y = RUNNER_GROUND_Y};
                title_since = now;
            } else if ((screen == TITLE && (pressed & (JUMP_BUTTONS | BUTTON_ENTER))) ||
                       (screen == FINISHED && ((released & BUTTON_ENTER) ||
                        ((released & JUMP_BUTTONS) && now - crashed_at >= RESTART_DELAY_US)))) {
                game_start(&game, (uint32_t)now, screen == TITLE, game.runner_x);
                audio_restart();
                audio_effect(SOUND_JUMP);
                screen = RUNNING;
            }
            break;
        case PAUSED:
            if (pressed & (BUTTON_A | BUTTON_ENTER | BUTTON_P)) {
                if (!(current & DUCK_BUTTONS)) game_duck(&game, false);
                screen = RUNNING;
            } else if (pressed & BUTTON_B) {
                screen = TITLE;
                game = (game_t){.runner_x = RUNNER_START_X, .runner_y = RUNNER_GROUND_Y};
                title_since = now;
            }
            break;
        case RUNNING:
            if (pressed & BUTTON_P) {
                screen = PAUSED;
                break;
            }
            if ((pressed & (JUMP_BUTTONS | BUTTON_ENTER)) && game_jump(&game)) audio_effect(SOUND_JUMP);
            if ((released & (JUMP_BUTTONS | BUTTON_ENTER)) && !(current & (JUMP_BUTTONS | BUTTON_ENTER)))
                game_end_jump(&game);
            if (!!(held & DUCK_BUTTONS) != !!(current & DUCK_BUTTONS))
                game_duck(&game, (current & DUCK_BUTTONS) != 0);

            frame_time += (now - previous_time) * TICKS_PER_SECOND;
            while (frame_time >= MICROSECONDS_PER_SECOND) {
                frame_time -= MICROSECONDS_PER_SECOND;
                sound_t sound = game_tick(&game);
                audio_effect(sound);
                advanced = true;
                if (sound == SOUND_CRASH) {
                    screen = FINISHED;
                    crashed_at = now;
                    // 저장에 실패해도 이번 실행 동안은 화면에 최고기록을 보인다
                    records_update_high_score(&records, score(&game));
                    break;
                }
            }
            break;
        }
        if (screen != previous) frame_time = 0;
        held = current;
        previous_time = now;
        const bool next_blink = screen == TITLE &&
            (now - title_since) % BLINK_INTERVAL_US >= BLINK_INTERVAL_US - BLINK_DURATION_US;
        audio_update(&game, screen, now);
        redraw_pending = redraw_pending || advanced || screen != previous || next_blink != blink;
        if (redraw_pending && platform_frame_ready()) {
            draw_game(&game, screen, next_blink, records.high_score);
            redraw_pending = false;
        }
        blink = next_blink;
    }
}
