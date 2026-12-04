#pragma once

#include "block.h"

enum { MAP_H = 24, MAP_W = 10 };

typedef struct {
    BlockType cells[MAP_H][MAP_W];
} Map;

bool map_can_place(const Map *map, Block block);
bool map_lock(Map *map, Block block);
unsigned map_clear_rows(Map *map);
