#ifndef GAME2048_APP_H
#define GAME2048_APP_H

#include "game.h"
#include "records.h"

typedef enum {
    TITLE, PLAYING, PAUSED, CONFIRM_NEW, CONFIRM_TITLE, REACHED_GOAL, GAME_OVER
} screen_t;

enum { START_GAME, EXIT_GAME, TITLE_ITEM_COUNT };
enum { RESUME_GAME, NEW_GAME, RETURN_TITLE, PAUSE_ITEM_COUNT };
enum { MS_PER_SECOND = 1000 };

typedef struct {
    game_t game;
    records_t records;
    screen_t screen;
    int selection;
    bool show_tiles;
    bool round_active;
    bool save_error;
    uint64_t elapsed_ms;
    uint64_t resumed_ms;
} app_t;

void display(const app_t* app, uint64_t elapsed_ms);

#endif
