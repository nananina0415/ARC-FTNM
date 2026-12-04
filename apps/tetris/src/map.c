#include "map.h"

bool map_can_place(const Map *map, Block block)
{
    Cell cells[BLOCK_CELLS];
    block_cells(block, cells);
    for (int i = 0; i < BLOCK_CELLS; ++i) {
        const Cell cell = cells[i];
        if (cell.row >= MAP_H || cell.col < 0 || cell.col >= MAP_W ||
            (cell.row >= 0 && map->cells[cell.row][cell.col] != BLOCK_NONE)) {
            return false;
        }
    }
    return true;
}

bool map_lock(Map *map, Block block)
{
    Cell cells[BLOCK_CELLS];
    block_cells(block, cells);
    for (int i = 0; i < BLOCK_CELLS; ++i) {
        if (cells[i].row < 0) return false;
    }
    for (int i = 0; i < BLOCK_CELLS; ++i) {
        map->cells[cells[i].row][cells[i].col] = block.type;
    }
    return true;
}

unsigned map_clear_rows(Map *map)
{
    int target = MAP_H - 1;
    for (int row = MAP_H - 1; row >= 0; --row) {
        bool full = true;
        for (int col = 0; col < MAP_W; ++col) {
            if (map->cells[row][col] == BLOCK_NONE) {
                full = false;
                break;
            }
        }
        if (full) continue;

        if (row != target) {
            for (int col = 0; col < MAP_W; ++col) {
                map->cells[target][col] = map->cells[row][col];
            }
        }
        --target;
    }
    const unsigned cleared = (unsigned)(target + 1);
    for (int row = target; row >= 0; --row) {
        for (int col = 0; col < MAP_W; ++col) map->cells[row][col] = BLOCK_NONE;
    }
    return cleared;
}
