#pragma once

#include "utils.h"

enum { BLOCK_CELLS = 4 };

typedef enum {
    BLOCK_NONE, BLOCK_I, BLOCK_O, BLOCK_T, BLOCK_S, BLOCK_Z, BLOCK_J, BLOCK_L,
    BLOCK_TYPE_COUNT
} BlockType;

typedef enum { D0, D90, D180, D270 } BlockRotate;
typedef struct { int row, col; } Cell;
typedef struct {
    BlockType type;
    BlockRotate rotation;
    Cell origin;
} Block;

extern const uint32_t BLOCK_COLOR[BLOCK_TYPE_COUNT];
void block_cells(Block block, Cell cells[BLOCK_CELLS]);
