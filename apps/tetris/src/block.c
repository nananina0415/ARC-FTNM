#include "block.h"

const uint32_t BLOCK_COLOR[BLOCK_TYPE_COUNT] = {
    [BLOCK_I] = 0x00ffff, [BLOCK_O] = 0xffff00, [BLOCK_T] = 0x800080,
    [BLOCK_S] = 0x00ff00, [BLOCK_Z] = 0xff0000, [BLOCK_J] = 0x0000ff,
    [BLOCK_L] = 0xffa500
};

static const Cell shapes[BLOCK_TYPE_COUNT][BLOCK_CELLS] = {
    [BLOCK_I] = {{1, 0}, {1, 1}, {1, 2}, {1, 3}},
    [BLOCK_O] = {{1, 1}, {1, 2}, {2, 1}, {2, 2}},
    [BLOCK_T] = {{0, 1}, {1, 0}, {1, 1}, {1, 2}},
    [BLOCK_S] = {{0, 1}, {0, 2}, {1, 0}, {1, 1}},
    [BLOCK_Z] = {{0, 0}, {0, 1}, {1, 1}, {1, 2}},
    [BLOCK_J] = {{0, 0}, {1, 0}, {1, 1}, {1, 2}},
    [BLOCK_L] = {{0, 2}, {1, 0}, {1, 1}, {1, 2}}
};

void block_cells(Block block, Cell cells[BLOCK_CELLS])
{
    const int axis = block.type == BLOCK_I ? 3 : 2;
    for (int i = 0; i < BLOCK_CELLS; ++i) {
        Cell cell = shapes[block.type][i];
        if (block.type != BLOCK_O) {
            for (int turn = 0; turn < (int)block.rotation; ++turn) {
                cell = (Cell){axis - cell.col, cell.row};
            }
        }
        cells[i] = (Cell){cell.row + block.origin.row, cell.col + block.origin.col};
    }
}
