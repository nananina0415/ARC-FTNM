#include "game.h"

// 2048.c 타일 이동 알고리즘. Copyright (c) 2024 Maurits van der Schee, MIT (../LICENSE-2048).
static int slide_target(const uint8_t row[BOARD_SIZE], int from, int stop)
{
    for (int to = from; to > stop; --to) {
        const uint8_t next = row[to - 1];
        if (next != 0) return next == row[from] ? to - 1 : to;
    }
    return stop;
}

static bool slide_row(game_t* game, uint8_t row[BOARD_SIZE])
{
    bool moved = false;
    int stop = 0;
    for (int from = 1; from < BOARD_SIZE; ++from) {
        if (row[from] == 0) continue;
        const int target = slide_target(row, from, stop);
        if (target == from) continue;

        if (row[target] == 0) {
            row[target] = row[from];
        } else {
            const uint8_t power = ++row[target];
            game->score += tile_value(power);
            if (power > game->peak) game->peak = power;
            // 이번 이동에서 합친 타일은 다음 쌍의 대상에서 제외한다.
            stop = target + 1;
        }
        row[from] = 0;
        moved = true;
    }
    return moved;
}

static uint32_t random_below(game_t* game, uint32_t bound)
{
    const uint32_t limit = UINT32_MAX - UINT32_MAX % bound;
    uint32_t value = game->random_state;
    do {
        value ^= value << 13;
        value ^= value >> 17;
        value ^= value << 5;
    } while (value > limit);
    game->random_state = value;
    return (value - 1) % bound;
}

static void spawn_tile(game_t* game)
{
    uint8_t* empty[BOARD_SIZE * BOARD_SIZE];
    unsigned count = 0;
    for (int y = 0; y < BOARD_SIZE; ++y) {
        for (int x = 0; x < BOARD_SIZE; ++x) {
            if (game->board[y][x] == 0) empty[count++] = &game->board[y][x];
        }
    }
    if (count == 0) return;

    uint8_t* slot = empty[random_below(game, count)];
    const uint8_t power = random_below(game, 10) == 0 ? 2 : 1;
    *slot = power;
    if (power > game->peak) game->peak = power;
}

void game_start(game_t* game, uint32_t seed)
{
    *game = (game_t){.random_state = seed ? seed : 1};
    spawn_tile(game);
    spawn_tile(game);
}

bool game_move(game_t* game, direction_t direction)
{
    if (direction == STILL) return false;
    const bool vertical = direction == UP || direction == DOWN;
    const bool reversed = direction == RIGHT || direction == DOWN;
    bool moved = false;
    for (int line = 0; line < BOARD_SIZE; ++line) {
        uint8_t* cells[BOARD_SIZE];
        uint8_t row[BOARD_SIZE];
        for (int i = 0; i < BOARD_SIZE; ++i) {
            const int step = reversed ? BOARD_SIZE - 1 - i : i;
            cells[i] = vertical ? &game->board[step][line] : &game->board[line][step];
            row[i] = *cells[i];
        }
        if (slide_row(game, row)) {
            for (int i = 0; i < BOARD_SIZE; ++i) *cells[i] = row[i];
            moved = true;
        }
    }
    if (moved) spawn_tile(game);
    return moved;
}

bool game_can_move(const game_t* game)
{
    for (int y = 0; y < BOARD_SIZE; ++y) {
        for (int x = 0; x < BOARD_SIZE; ++x) {
            const uint8_t tile = game->board[y][x];
            if (tile == 0 || (x + 1 < BOARD_SIZE && tile == game->board[y][x + 1]) ||
                (y + 1 < BOARD_SIZE && tile == game->board[y + 1][x])) return true;
        }
    }
    return false;
}
