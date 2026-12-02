#include <curses.h>
#include <stdlib.h>
#include <stdio.h>
#include "core/rogue.h"

/* 기본 지형과 플래그를 가진 암석은 블록 없이 표현한다. */
enum { BLOCK_WIDTH = 8, BLOCK_COLS = (MAXCOLS + BLOCK_WIDTH - 1) / BLOCK_WIDTH };
typedef struct {
    uint8_t kind;
    uint8_t flags;
} terrain_cell;

static const terrain_cell rock = {TERRAIN_ROCK, F_REAL};
typedef terrain_cell *terrain_row[BLOCK_COLS];
static terrain_row terrain_storage[2][MAXLINES];
static terrain_row *blocks = terrain_storage[0];

void swap_terrain_storage(void)
{
    blocks = blocks == terrain_storage[0] ? terrain_storage[1] : terrain_storage[0];
}

static terrain_cell *cell_at(int y, int x, bool allocate, bool required)
{
    if (y < 0 || y >= MAXLINES || x < 0 || x >= MAXCOLS)
        return NULL;
    terrain_cell **block = &blocks[y][x / BLOCK_WIDTH];
    if (!*block && allocate) {
        *block = malloc(BLOCK_WIDTH * sizeof **block);
        if (!*block) {
            if (!required)
                return NULL;
            fputs(lang_text(TXT_TERRAIN_ALLOCATION_ERROR), stderr);
            exit(EXIT_FAILURE);
        }
        for (int i = 0; i < BLOCK_WIDTH; ++i)
            (*block)[i] = rock;
    }
    return *block ? &(*block)[x % BLOCK_WIDTH] : NULL;
}

terrain_kind terrain_at(int y, int x)
{
    const terrain_cell *cell = cell_at(y, x, FALSE, FALSE);
    return cell ? cell->kind : TERRAIN_ROCK;
}

void set_terrain(int y, int x, terrain_kind terrain)
{
    terrain_cell *cell = cell_at(y, x, terrain != TERRAIN_ROCK, TRUE);
    if (cell)
        cell->kind = (uint8_t)terrain;
}

int terrain_flags(int y, int x)
{
    const terrain_cell *cell = cell_at(y, x, FALSE, FALSE);
    return cell ? cell->flags : F_REAL;
}

void set_terrain_flags(int y, int x, int flags)
{
    terrain_cell *cell = cell_at(y, x, (uint8_t)flags != F_REAL, TRUE);
    if (cell)
        cell->flags = (uint8_t)flags;
}

void mark_terrain(int y, int x, int flags)
{
    set_terrain_flags(y, x, terrain_flags(y, x) | flags);
}

void unmark_terrain(int y, int x, int flags)
{
    set_terrain_flags(y, x, terrain_flags(y, x) & ~flags);
}

bool restore_terrain_cell(int y, int x, terrain_kind kind, int flags)
{
    if (kind == TERRAIN_ROCK && (uint8_t)flags == F_REAL)
        return TRUE;
    terrain_cell *cell = cell_at(y, x, TRUE, FALSE);
    if (!cell)
        return FALSE;
    *cell = (terrain_cell){(uint8_t)kind, (uint8_t)flags};
    return TRUE;
}

void clear_terrain(void)
{
    for (int y = 0; y < MAXLINES; ++y)
        for (int i = 0; i < BLOCK_COLS; ++i) {
            free(blocks[y][i]);
            blocks[y][i] = NULL;
        }
}
