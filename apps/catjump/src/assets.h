#ifndef CATJUMP_ASSETS_H
#define CATJUMP_ASSETS_H

#include <stddef.h>

#include "game.h"

enum { SPRITE_NIGHT_LIGHT = 0x1000000 };

typedef struct {
    uint8_t x, y, width, height;
    uint32_t color;
} sprite_block_t;

typedef struct {
    const sprite_block_t* blocks;
    size_t count;
    int width, height, density;
} sprite_t;

const sprite_t* runner_sprite(const game_t* game, screen_t screen, bool blink);
const sprite_t* hazard_sprite(const hazard_t* hazard);
const sprite_t* cloud_sprite(void);

#endif
