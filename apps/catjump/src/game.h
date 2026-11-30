#ifndef CATJUMP_GAME_H
#define CATJUMP_GAME_H

#include <stdbool.h>
#include <stdint.h>

enum {
    VIEW_WIDTH = 320, VIEW_HEIGHT = 240, TRACK_Y = 181,
    WORLD_WIDTH = 600, WORLD_GROUND = 140, RUNNER_X = 50,
    RUNNER_WIDTH = 44, RUNNER_HEIGHT = 47, DUCK_WIDTH = 59,
    RUNNER_GROUND_Y = WORLD_GROUND - RUNNER_HEIGHT,
    MAX_BOX_GROUP = 3, HAZARD_COUNT = 6, TICKS_PER_SECOND = 60,
    INTRO_TICKS = TICKS_PER_SECOND * 4 / 10, RUNNER_START_X = RUNNER_X - INTRO_TICKS,
    SPEED_UNIT = 1000, INITIAL_SPEED = 6 * SPEED_UNIT, MAX_SPEED = 13 * SPEED_UNIT,
    RESTART_DELAY_US = 1200000
};

typedef enum { BOX_LOW, BOX_TALL, PAPER_PLANE, HAZARD_TYPES } hazard_kind_t;
typedef enum { TITLE, RUNNING, PAUSED, FINISHED } screen_t;
typedef enum { SOUND_NONE, SOUND_JUMP, SOUND_CRASH, SOUND_SCORE } sound_t;
typedef enum { DAYLIGHT, SUNSET, NIGHT_FULL, NIGHT_CRESCENT, DAWN } sky_phase_t;

typedef enum { WEATHER_CLEAR, WEATHER_RAIN, WEATHER_SNOW } weather_t;

typedef struct {
    hazard_kind_t kind;
    int x, y, width, height, gap, speed_offset;
    unsigned group, age;
} hazard_t;

typedef struct {
    uint64_t distance;
    uint32_t ticks, random, weather_random;
    weather_t weather;
    sky_phase_t sky;
    int speed, runner_x, runner_y, jump_velocity;
    bool jumping, reached_min_height, speed_drop, duck;
    bool opening_jump;
    unsigned intro_ticks, running_ticks, flash_ticks;
    uint64_t milestone;
    hazard_kind_t last_hazard;
    unsigned hazard_repeats, hazard_count;
    hazard_t hazards[HAZARD_COUNT];
} game_t;

void game_start(game_t* game, uint32_t seed, bool opening, int runner_x);
bool game_jump(game_t* game);
void game_end_jump(game_t* game);
void game_duck(game_t* game, bool pressed);
sound_t game_tick(game_t* game);
uint64_t score(const game_t* game);

#endif
