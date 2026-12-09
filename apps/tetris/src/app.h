#pragma once

#include "controls.h"
#include "game.h"
#include "name_entry.h"
#include "records.h"
#include "sound_settings.h"

typedef enum { TITLE, PLAYING, PAUSED, GAME_OVER, ENTER_NAME, SETTINGS } Screen;
enum {
    TITLE_PLAY, TITLE_SETTINGS, TITLE_EXIT, TITLE_COUNT,
    PAUSE_RESUME = 0, PAUSE_RESTART, PAUSE_SETTINGS, PAUSE_TITLE, PAUSE_COUNT,
    // 설정 화면 줄: 음악 볼륨, 동작별 입력(ACTION_COUNT줄), 기본 배치, 돌아가기
    SETTINGS_VOLUME = 0, SETTINGS_FIRST_ACTION, SETTINGS_DEFAULTS = SETTINGS_FIRST_ACTION + ACTION_COUNT,
    SETTINGS_BACK, SETTINGS_COUNT
};

typedef struct {
    Game game;
    Records records;
    Controls controls;
    SoundSettings sound;
    NameEntry name_entry;
    Screen screen, after_name, settings_return;
    int selection, settings_selection;
    // 설정에서 동작 줄을 A로 고른 뒤 할당할 입력을 기다리는 중
    bool settings_waiting;
    int final_rank;
    uint64_t elapsed_ms, resumed_ms, queue_shift_ms;
    bool round_active, save_error, restart_bgm;
} App;

void display(const App *app, uint64_t elapsed_seconds, unsigned queue_offset_percent);
