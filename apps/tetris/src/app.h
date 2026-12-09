#pragma once

#include "game.h"
#include "name_entry.h"
#include "records.h"

typedef enum { TITLE, PLAYING, PAUSED, GAME_OVER, ENTER_NAME, SETTINGS } Screen;
enum {
    TITLE_PLAY, TITLE_SETTINGS, TITLE_EXIT, TITLE_COUNT,
    PAUSE_RESUME = 0, PAUSE_RESTART, PAUSE_SETTINGS, PAUSE_TITLE, PAUSE_COUNT
};

typedef struct {
    Game game;
    Records records;
    NameEntry name_entry;
    Screen screen, after_name, settings_return;
    int selection;
    int final_rank;
    uint64_t elapsed_ms, resumed_ms, queue_shift_ms;
    bool round_active, save_error, restart_bgm;
} App;

void display(const App *app, uint64_t elapsed_seconds, unsigned queue_offset_percent);
