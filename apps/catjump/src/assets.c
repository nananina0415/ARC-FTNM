#include "assets.h"

#define DENSE_SPRITE(blocks_, width_, height_, density_) \
    { blocks_, sizeof(blocks_) / sizeof(*(blocks_)), width_, height_, density_ }
#define SPRITE(blocks_, width_, height_) DENSE_SPRITE(blocks_, width_, height_, 1)

#ifdef CATJUMP_USE_ATLAS
#include "sprite_atlas.h"

const sprite_t* runner_sprite(const game_t* game, screen_t screen, bool blink)
{
    if (screen == TITLE) return blink ? &atlas_blink : &atlas_idle;
    if (screen == FINISHED) return &atlas_crash;
    if (game->jumping) return &atlas_idle;
    if (game->duck) return (game->ticks * 8 / TICKS_PER_SECOND) % 2 ? &atlas_duck_2 : &atlas_duck_1;
    return (game->ticks * 12 / TICKS_PER_SECOND) % 2 ? &atlas_run_2 : &atlas_run_1;
}

const sprite_t* hazard_sprite(const hazard_t* hazard)
{
    static const sprite_t* const box_variants[PAPER_PLANE][MAX_BOX_GROUP] = {
        [BOX_LOW] = { &atlas_box_low_1, &atlas_box_low_2, &atlas_box_low_3 },
        [BOX_TALL] = { &atlas_box_tall_1, &atlas_box_tall_2, &atlas_box_tall_3 }
    };
    if (hazard->kind == PAPER_PLANE) {
        return (hazard->age / (TICKS_PER_SECOND / 6)) % 2 ? &atlas_plane_2 : &atlas_plane_1;
    }
    return box_variants[hazard->kind][hazard->group];
}

const sprite_t* cloud_sprite(void)
{
    return &atlas_cloud;
}
#else
enum {
    CAT_ART_WIDTH = 27, CAT_ART_HEIGHT = 16, DUCK_HEIGHT = 10,
    LOW_BOX_WIDTH = 15, LOW_BOX_HEIGHT = 10, TALL_BOX_WIDTH = 21, TALL_BOX_HEIGHT = 20,
    PLANES_WIDTH = 20, PLANES_HEIGHT = 12, SPRITE_INK = 0x30343b
};

static const sprite_block_t standing_blocks[] = {
    { 0, 0, 4, 2, SPRITE_INK }, { 3, 1, 2, 8, SPRITE_INK },
    { 3, 8, 6, 2, SPRITE_INK }, { 7, 7, 14, 6, SPRITE_INK },
    { 9, 12, 3, 4, SPRITE_INK }, { 17, 12, 3, 4, SPRITE_INK },
    { 19, 2, 2, 4, SPRITE_INK }, { 24, 2, 2, 4, SPRITE_INK },
    { 18, 5, 8, 2, SPRITE_INK }, { 18, 7, 4, 2, SPRITE_INK },
    { 24, 7, 3, 2, SPRITE_INK }, { 18, 9, 9, 3, SPRITE_INK }, { 23, 7, 1, 1, SPRITE_NIGHT_LIGHT }
};

static const sprite_block_t ducking_blocks[] = {
    { 0, 1, 4, 2, SPRITE_INK }, { 3, 2, 2, 5, SPRITE_INK },
    { 4, 6, 4, 2, SPRITE_INK }, { 7, 5, 13, 5, SPRITE_INK },
    { 20, 2, 2, 3, SPRITE_INK }, { 24, 2, 2, 3, SPRITE_INK },
    { 19, 4, 7, 2, SPRITE_INK }, { 19, 6, 3, 2, SPRITE_INK },
    { 24, 6, 3, 2, SPRITE_INK }, { 19, 8, 8, 2, SPRITE_INK }, { 23, 6, 1, 1, SPRITE_NIGHT_LIGHT }
};

#define BOX(x, width, height) \
    { (x), 2, (width) - 1, (height) - 2, SPRITE_INK }, \
    { (x), 0, (width) / 2 - 1, 2, SPRITE_INK }, \
    { (x) + (width) / 2 + 1, 0, (width) - (width) / 2 - 2, 2, SPRITE_INK }
#define LOW_BOX(x) BOX(x, LOW_BOX_WIDTH, LOW_BOX_HEIGHT)
#define TALL_BOX(x) BOX(x, TALL_BOX_WIDTH, TALL_BOX_HEIGHT)

static const sprite_block_t low_single[] = { LOW_BOX(0) };
static const sprite_block_t low_pair[] = { LOW_BOX(0), LOW_BOX(LOW_BOX_WIDTH) };
static const sprite_block_t low_trio[] = { LOW_BOX(0), LOW_BOX(LOW_BOX_WIDTH), LOW_BOX(2 * LOW_BOX_WIDTH) };
static const sprite_block_t tall_single[] = { TALL_BOX(0) };
static const sprite_block_t tall_pair[] = { TALL_BOX(0), TALL_BOX(TALL_BOX_WIDTH) };
static const sprite_block_t tall_trio[] = {
    TALL_BOX(0), TALL_BOX(TALL_BOX_WIDTH), TALL_BOX(2 * TALL_BOX_WIDTH)
};

static const sprite_block_t plane_blocks[] = {
    { 0, 5, 18, 2, SPRITE_INK }, { 5, 3, 14, 2, SPRITE_INK },
    { 10, 1, 10, 2, SPRITE_INK }, { 4, 7, 9, 2, SPRITE_INK },
    { 8, 9, 7, 2, SPRITE_INK }, { 12, 11, 5, 1, SPRITE_INK }
};

static const sprite_t runner_standing = SPRITE(standing_blocks, CAT_ART_WIDTH, CAT_ART_HEIGHT);
static const sprite_t runner_ducking = SPRITE(ducking_blocks, CAT_ART_WIDTH, DUCK_HEIGHT);
static const sprite_t plane_art = SPRITE(plane_blocks, PLANES_WIDTH, PLANES_HEIGHT);
static const sprite_t box_art[PAPER_PLANE][MAX_BOX_GROUP] = {
    [BOX_LOW] = {
        SPRITE(low_single, LOW_BOX_WIDTH, LOW_BOX_HEIGHT),
        SPRITE(low_pair, 2 * LOW_BOX_WIDTH, LOW_BOX_HEIGHT),
        SPRITE(low_trio, 3 * LOW_BOX_WIDTH, LOW_BOX_HEIGHT)
    },
    [BOX_TALL] = {
        SPRITE(tall_single, TALL_BOX_WIDTH, TALL_BOX_HEIGHT),
        SPRITE(tall_pair, 2 * TALL_BOX_WIDTH, TALL_BOX_HEIGHT),
        SPRITE(tall_trio, 3 * TALL_BOX_WIDTH, TALL_BOX_HEIGHT)
    }
};

const sprite_t* runner_sprite(const game_t* game, screen_t screen, bool blink)
{
    (void)blink;
    return game->duck && screen != FINISHED ? &runner_ducking : &runner_standing;
}

const sprite_t* hazard_sprite(const hazard_t* hazard)
{
    if (hazard->kind == PAPER_PLANE) return &plane_art;
    return &box_art[hazard->kind][hazard->group];
}

const sprite_t* cloud_sprite(void)
{
    return NULL;
}
#endif

