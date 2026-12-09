#include "game.h"

enum {
    LINES_PER_LEVEL = 10, FIRST_FALL_MS = 760, MIN_FALL_MS = 75, LEVEL_STEP_MS = 55,
    LOCK_DELAY_MS = 500
};

static uint32_t next_random(Game *game)
{
    uint32_t value = game->random;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->random = value;
    return value;
}

static BlockType take_block(Game *game)
{
    const unsigned count = sizeof game->bag / sizeof game->bag[0];
    if (game->bag_index == count) {
        for (unsigned i = 0; i < count; ++i) game->bag[i] = (BlockType)(BLOCK_I + i);
        for (unsigned i = count - 1; i > 0; --i) {
            const unsigned j = next_random(game) % (i + 1);
            const BlockType swap = game->bag[j];
            game->bag[j] = game->bag[i];
            game->bag[i] = swap;
        }
        game->bag_index = 0;
    }
    return game->bag[game->bag_index++];
}

uint32_t game_level(const Game *game)
{
    return game->lines / LINES_PER_LEVEL + 1;
}

static unsigned fall_interval(const Game *game)
{
    const uint32_t steps = game_level(game) - 1;
    if (steps > (FIRST_FALL_MS - MIN_FALL_MS) / LEVEL_STEP_MS) return MIN_FALL_MS;
    return FIRST_FALL_MS - steps * LEVEL_STEP_MS;
}

void game_resume(Game *game, uint64_t now_ms)
{
    game->next_fall_ms = now_ms + fall_interval(game);
}

static void reset_lock_delay(Game *game, uint64_t now_ms)
{
    Block below = game->active;
    ++below.origin.row;
    game->lock_at_ms = map_can_place(&game->map, below) ? 0 : now_ms + LOCK_DELAY_MS;
}

static void spawn(Game *game, BlockType type, uint64_t now_ms)
{
    game->active = (Block){type, D0, {0, (MAP_W - 4) / 2}};
    game->over = !map_can_place(&game->map, game->active);
    game->lock_at_ms = 0;
    if (!game->over) reset_lock_delay(game, now_ms);
    game_resume(game, now_ms);
}

static void spawn_next(Game *game, uint64_t now_ms)
{
    const BlockType type = game->next[0];
    for (int i = 1; i < NEXT_COUNT; ++i) game->next[i - 1] = game->next[i];
    game->next[NEXT_COUNT - 1] = take_block(game);
    ++game->queue_position;
    spawn(game, type, now_ms);
}

void game_start(Game *game, uint32_t seed, uint64_t now_ms)
{
    *game = (Game){.random = seed ? seed : 1, .bag_index = BLOCK_TYPE_COUNT - 1};
    spawn(game, take_block(game), now_ms);
    for (int i = 0; i < NEXT_COUNT; ++i) game->next[i] = take_block(game);
}

static bool place(Game *game, Block target, uint64_t now_ms)
{
    if (!map_can_place(&game->map, target)) return false;
    game->active = target;
    reset_lock_delay(game, now_ms);
    return true;
}

bool game_move(Game *game, int direction, uint64_t now_ms)
{
    Block target = game->active;
    target.origin.col += direction;
    return place(game, target, now_ms);
}

bool game_rotate(Game *game, BlockRotate turn, uint64_t now_ms)
{
    if (game->active.type == BLOCK_O) return false;
    static const Cell adjustments[] = {{0, 0}, {0, -1}, {0, 1}, {0, -2}, {0, 2}, {-1, 0}, {-2, 0}};
    Block rotated = game->active;
    rotated.rotation = (BlockRotate)((rotated.rotation + turn) % 4);
    for (unsigned i = 0; i < sizeof adjustments / sizeof adjustments[0]; ++i) {
        Block target = rotated;
        target.origin.row += adjustments[i].row;
        target.origin.col += adjustments[i].col;
        if (place(game, target, now_ms)) return true;
    }
    return false;
}

bool game_hold(Game *game, uint64_t now_ms)
{
    if (game->hold_used) return false;
    const BlockType held = game->held;
    game->held = game->active.type;
    game->hold_used = true;
    if (held == BLOCK_NONE) spawn_next(game, now_ms);
    else spawn(game, held, now_ms);
    return true;
}

Block game_landing(const Game *game)
{
    Block landing = game->active;
    Block candidate = landing;
    for (++candidate.origin.row; map_can_place(&game->map, candidate); ++candidate.origin.row) {
        landing = candidate;
    }
    return landing;
}

static void add_score(Game *game, uint64_t points)
{
    const uint64_t total = game->score + points;
    game->score = total > UINT32_MAX ? UINT32_MAX : (uint32_t)total;
}

static void settle(Game *game, uint64_t now_ms)
{
    if (!map_lock(&game->map, game->active)) {
        game->over = true;
        return;
    }
    static const unsigned row_points[] = {0, 100, 250, 450, 750};
    const unsigned cleared = map_clear_rows(&game->map);
    add_score(game, (uint64_t)row_points[cleared] * game_level(game));
    game->lines += cleared;
    game->hold_used = false;
    spawn_next(game, now_ms);
}

void game_drop(Game *game, uint64_t now_ms)
{
    const Block landing = game_landing(game);
    add_score(game, 2u * (unsigned)(landing.origin.row - game->active.origin.row));
    game->active = landing;
    settle(game, now_ms);
}

static bool fall(Game *game, uint64_t now_ms)
{
    if (game->lock_at_ms) return false;
    Block target = game->active;
    ++target.origin.row;
    if (!place(game, target, now_ms)) return false;
    game_resume(game, now_ms);
    return true;
}

bool game_soft_drop(Game *game, uint64_t now_ms)
{
    if (!fall(game, now_ms)) return false;
    add_score(game, 1);
    return true;
}

bool game_update(Game *game, uint64_t now_ms)
{
    if (game->lock_at_ms) {
        if (now_ms < game->lock_at_ms) return false;
        settle(game, now_ms);
        return true;
    }
    return now_ms >= game->next_fall_ms && fall(game, now_ms);
}
