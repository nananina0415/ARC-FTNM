#pragma once

#include "map.h"

enum { NEXT_COUNT = 6 };

typedef struct {
    Map map;
    Block active;
    BlockType next[NEXT_COUNT], held;
    BlockType bag[BLOCK_TYPE_COUNT - 1];
    unsigned bag_index, queue_position;
    bool hold_used, over;
    uint32_t random, score, lines;
    uint64_t next_fall_ms, lock_at_ms;
} Game;

void game_start(Game *game, uint32_t seed, uint64_t now_ms);
void game_resume(Game *game, uint64_t now_ms);
bool game_update(Game *game, uint64_t now_ms);
bool game_move(Game *game, int direction, uint64_t now_ms);
bool game_rotate(Game *game, BlockRotate turn, uint64_t now_ms);
bool game_hold(Game *game, uint64_t now_ms);
void game_drop(Game *game, uint64_t now_ms);
bool game_soft_drop(Game *game, uint64_t now_ms);
Block game_landing(const Game *game);
uint32_t game_level(const Game *game);
