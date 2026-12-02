#ifndef ROGUE_DUNGEON_TILES_H
#define ROGUE_DUNGEON_TILES_H

#include <stdint.h>

typedef enum {
#define TILE_GLYPH(id, codepoint, color) DUNGEON_TILE_##id,
#define TILE_BITMAP(id, codepoint, color, ...) DUNGEON_TILE_##id,
#define TILE_SYMBOL(id, symbol, codepoint, color) DUNGEON_TILE_##id,
#define TILE_TAGGED_SYMBOL(id, symbol, codepoint, color, suffix) DUNGEON_TILE_##id,
#include "dungeon_tiles.def"
#undef TILE_GLYPH
#undef TILE_BITMAP
#undef TILE_SYMBOL
#undef TILE_TAGGED_SYMBOL
    DUNGEON_TILE_ASCII_FIRST,
    DUNGEON_TILE_ASCII_LAST = DUNGEON_TILE_ASCII_FIRST + '~' - ' '
} dungeon_tile;

typedef struct {
    uint32_t codepoint;
    uint32_t color;
    const uint16_t *bitmap;
    uint32_t suffix;
    int8_t facing_x, facing_y;
} dungeon_visual;

dungeon_tile dungeon_tile_at(int y, int x, int symbol);
dungeon_visual dungeon_tile_visual(dungeon_tile tile);

#endif
