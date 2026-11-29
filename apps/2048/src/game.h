#ifndef GAME2048_GAME_H
#define GAME2048_GAME_H

#include <stdbool.h>
#include <stdint.h>

enum { BOARD_SIZE = 4, GOAL_POWER = 11 };

typedef enum { STILL, LEFT, RIGHT, UP, DOWN } direction_t;

typedef struct {
    uint8_t board[BOARD_SIZE][BOARD_SIZE];
    uint64_t score;
    uint32_t random_state;
    uint8_t peak;
} game_t;

static inline uint64_t tile_value(uint8_t power)
{
    return power ? UINT64_C(1) << power : 0;
}

void game_start(game_t* game, uint32_t seed);
bool game_move(game_t* game, direction_t direction);
bool game_can_move(const game_t* game);

#endif
