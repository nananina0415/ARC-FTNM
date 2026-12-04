// Copyright 2014 The Chromium Authors. See Chromium-LICENSE.txt.
#include "game.h"

enum {
    VELOCITY_UNIT = SPEED_UNIT * 10, GRAVITY = 6 * VELOCITY_UNIT / 10,
    DROP_VELOCITY = -5 * VELOCITY_UNIT, MIN_JUMP_HEIGHT = 30, MAX_JUMP_Y = 30,
    CLEAR_TICKS = 3 * TICKS_PER_SECOND
};

typedef struct { int x, y, width, height; } box_t;

typedef struct {
    int width, height, y, multiple_speed, min_speed, min_gap;
    unsigned box_count;
    box_t boxes[5];
} obstacle_type_t;

static const obstacle_type_t obstacles[HAZARD_TYPES] = {
    [BOX_LOW] = {17, 35, 105, 4 * SPEED_UNIT, 0, 120, 3,
                 {{0,7,5,27}, {4,0,6,34}, {10,4,7,14}}},
    [BOX_TALL] = {25, 50, 90, 7 * SPEED_UNIT, 0, 120, 3,
                  {{0,12,7,38}, {8,0,7,49}, {13,10,10,38}}},
    [PAPER_PLANE] = {46, 40, 100, 999 * SPEED_UNIT, 85 * SPEED_UNIT / 10, 150, 5,
                     {{15,15,16,5}, {18,21,24,6}, {2,14,4,3}, {6,10,4,7}, {10,8,6,9}}}
};

static uint32_t random_next(uint32_t* state)
{
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    return *state = value;
}

static int random_between(game_t* game, int first, int last)
{
    return first + (int)(random_next(&game->random) % (unsigned)(last - first + 1));
}

static void select_weather(game_t* game)
{
    switch (random_next(&game->weather_random) % 10) {
    case 0: game->weather = WEATHER_RAIN; break;
    case 1: game->weather = WEATHER_SNOW; break;
    default: game->weather = WEATHER_CLEAR; break;
    }
}

void game_start(game_t* game, uint32_t seed, bool opening, int runner_x)
{
    const unsigned repeats = opening ? 0 : game->hazard_repeats;
    const hazard_kind_t previous_kind = game->last_hazard;
    *game = (game_t){.random = seed ? seed : 1, .speed = INITIAL_SPEED,
                     .runner_x = opening ? RUNNER_START_X : runner_x, .runner_y = RUNNER_GROUND_Y,
                     .opening_jump = opening, .hazard_repeats = repeats, .last_hazard = previous_kind};
    game->sky = DAYLIGHT;
    game->weather_random = game->random;
    select_weather(game);
    if (opening) game_jump(game);
}

bool game_jump(game_t* game)
{
    if (game->jumping || game->duck) return false;
    game->jump_velocity = -10 * VELOCITY_UNIT - game->speed;
    game->jumping = true;
    game->reached_min_height = false;
    game->speed_drop = false;
    return true;
}

void game_end_jump(game_t* game)
{
    if (game->reached_min_height && game->jump_velocity < DROP_VELOCITY)
        game->jump_velocity = DROP_VELOCITY;
}

void game_duck(game_t* game, bool pressed)
{
    if (pressed && game->jumping) {
        game->speed_drop = true;
        game->jump_velocity = VELOCITY_UNIT;
    } else {
        game->duck = pressed;
        game->speed_drop = false;
    }
}

static void update_jump(game_t* game)
{
    // Math.round는 음수의 정확한 반 픽셀도 큰 정수 쪽으로 반올림한다.
    int velocity = game->jump_velocity * (game->speed_drop ? 3 : 1);
    int rounded = velocity + VELOCITY_UNIT / 2;
    game->runner_y += rounded < 0 ? (rounded - VELOCITY_UNIT + 1) / VELOCITY_UNIT : rounded / VELOCITY_UNIT;
    game->jump_velocity += GRAVITY;
    if (game->runner_y < RUNNER_GROUND_Y - MIN_JUMP_HEIGHT || game->speed_drop)
        game->reached_min_height = true;
    if (game->runner_y < MAX_JUMP_Y || game->speed_drop) game_end_jump(game);
    if (game->runner_y > RUNNER_GROUND_Y) {
        game->runner_y = RUNNER_GROUND_Y;
        game->jump_velocity = 0;
        game->duck = game->speed_drop;
        game->jumping = game->speed_drop = false;
        if (game->opening_jump) {
            game->opening_jump = false;
            game->intro_ticks = INTRO_TICKS;
        }
    }
}

static void add_obstacle(game_t* game)
{
    hazard_kind_t kind;
    do {
        kind = (hazard_kind_t)random_between(game, 0, HAZARD_TYPES - 1);
    } while (obstacles[kind].min_speed > game->speed ||
             (kind == game->last_hazard && game->hazard_repeats >= 2));

    const obstacle_type_t* type = &obstacles[kind];
    unsigned size = random_between(game, 1, MAX_BOX_GROUP);
    if (game->speed < type->multiple_speed) size = 1;
    hazard_t* hazard = &game->hazards[game->hazard_count++];
    *hazard = (hazard_t){.kind = kind, .x = WORLD_WIDTH + type->width,
                         .y = type->y, .width = type->width * (int)size,
                         .height = type->height, .group = size - 1};
    if (kind == PAPER_PLANE) {
        hazard->y -= 25 * random_between(game, 0, 2);
        hazard->speed_offset = (random_between(game, 0, 1) ? 8 : -8) * SPEED_UNIT / 10;
    }
    int min_gap = (hazard->width * game->speed + type->min_gap * (6 * SPEED_UNIT / 10) + SPEED_UNIT / 2) / SPEED_UNIT;
    hazard->gap = random_between(game, min_gap, (3 * min_gap + 1) / 2);
    game->hazard_repeats = kind == game->last_hazard ? game->hazard_repeats + 1 : 1;
    game->last_hazard = kind;
}

static void update_obstacles(game_t* game)
{
    unsigned visible = 0;
    for (unsigned i = 0; i < game->hazard_count; ++i) {
        hazard_t hazard = game->hazards[i];
        hazard.x -= (game->speed + hazard.speed_offset) / SPEED_UNIT;
        ++hazard.age;
        if (hazard.x + hazard.width > 0) game->hazards[visible++] = hazard;
    }
    game->hazard_count = visible;
    if (visible == HAZARD_COUNT) return;
    if (visible) {
        const hazard_t* last = &game->hazards[visible - 1];
        if (last->x + last->width + last->gap >= WORLD_WIDTH) return;
    }
    add_obstacle(game);
}

static bool overlaps(box_t a, box_t b)
{
    return a.x < b.x + b.width && a.x + a.width > b.x &&
           a.y < b.y + b.height && a.y + a.height > b.y;
}

static bool hits_runner(const game_t* game, const hazard_t* hazard)
{
    static const box_t standing[] = {{22,0,17,16}, {1,18,30,9}, {10,35,14,8},
                                     {1,24,29,5}, {5,30,21,4}, {9,34,15,4}};
    static const box_t ducking = {1,18,55,25};
    box_t runner = {game->runner_x + 1, game->runner_y + 1, RUNNER_WIDTH - 2, RUNNER_HEIGHT - 2};
    box_t obstacle = {hazard->x + 1, hazard->y + 1, hazard->width - 2, hazard->height - 2};
    if (!overlaps(runner, obstacle)) return false;

    const obstacle_type_t* type = &obstacles[hazard->kind];
    for (unsigned i = 0; i < type->box_count; ++i) {
        box_t part = type->boxes[i];
        if (hazard->group && i == 1)
            part.width = hazard->width - type->boxes[0].width - type->boxes[2].width;
        if (hazard->group && i == 2) part.x = hazard->width - part.width;
        part.x += obstacle.x;
        part.y += obstacle.y;
        unsigned count = game->duck ? 1 : sizeof(standing) / sizeof(*standing);
        for (unsigned j = 0; j < count; ++j) {
            box_t body = game->duck ? ducking : standing[j];
            body.x += runner.x;
            body.y += runner.y;
            if (overlaps(body, part)) return true;
        }
    }
    return false;
}

static sky_phase_t sky_phase(uint64_t points);

sound_t game_tick(game_t* game)
{
    ++game->ticks;
    if (game->jumping) update_jump(game);
    if (game->running_ticks <= CLEAR_TICKS) ++game->running_ticks;
    if (game->intro_ticks) {
        if (game->runner_x < RUNNER_X) ++game->runner_x;
        if (--game->intro_ticks == 0) game->running_ticks = 0;
    } else if (game->running_ticks > CLEAR_TICKS && !game->opening_jump) {
        update_obstacles(game);
        if (hits_runner(game, &game->hazards[0])) return SOUND_CRASH;
    }
    if (!game->opening_jump) game->distance += game->speed;
    if (game->speed < MAX_SPEED) ++game->speed;
    if (game->flash_ticks) --game->flash_ticks;
    uint64_t points = score(game);
    const sky_phase_t sky = sky_phase(points);
    if (sky != game->sky) {
        game->sky = sky;
        select_weather(game);
    }
    if (points && points % 100 == 0 && points != game->milestone) {
        game->milestone = points;
        game->flash_ticks = 2 * TICKS_PER_SECOND;
        return SOUND_SCORE;
    }
    return SOUND_NONE;
}

uint64_t score(const game_t* game)
{
    uint64_t pixels = (game->distance + SPEED_UNIT - 1) / SPEED_UNIT;
    return (pixels + 20) / 40;
}

static sky_phase_t sky_phase(uint64_t points)
{
    enum { DAY_POINTS = 160, TWILIGHT_POINTS = 80, NIGHT_POINTS = 160,
           CYCLE_POINTS = DAY_POINTS + NIGHT_POINTS + 2 * TWILIGHT_POINTS };
    const unsigned cycle = points % CYCLE_POINTS;
    if (cycle < DAY_POINTS) return DAYLIGHT;
    if (cycle < DAY_POINTS + TWILIGHT_POINTS) return SUNSET;
    if (cycle < DAY_POINTS + TWILIGHT_POINTS + NIGHT_POINTS)
        return points / CYCLE_POINTS % 2 == 0 ? NIGHT_FULL : NIGHT_CRESCENT;
    return DAWN;
}
