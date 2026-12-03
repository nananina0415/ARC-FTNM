#ifndef HAIKYU_MATCH_H
#define HAIKYU_MATCH_H

#include "engine.h"

#define HAIKYU_FIXED(n, d) ((haikyu_number)((int64_t)(n) * HAIKYU_NUMBER_ONE / (d)))
#define HAIKYU_PX(n) HAIKYU_FIXED(n, 1)
#define HAIKYU_BUTTON_BIT(button) (1u << (button))

enum { HAIKYU_POINTS_TO_WIN = 15, HAIKYU_SETS_TO_WIN = 2, HAIKYU_SPRITE_CELL = 127 };
enum { HAIKYU_PLAYER_SIZE = 80, HAIKYU_BALL_RADIUS = 18, HAIKYU_ARM_LENGTH = 35, HAIKYU_NET_HEIGHT = 200 };
enum haikyu_character_id { HINATA, KAGEYAMA, ASAHI, NISHINOYA, TSUKISHIMA, HAIKYU_CHARACTER_COUNT };
enum haikyu_serve_type { HAIKYU_UNDERHAND = 1, HAIKYU_OVERHAND = 2, HAIKYU_JUMP_SERVE = 4 };
enum haikyu_bot_profile { HAIKYU_BOT_ATTACK, HAIKYU_BOT_DEFENSE, HAIKYU_BOT_RALLY };

struct haikyu_character {
    const char *id, *name, *image_url;
    haikyu_number speed, power, physique, stamina;
    unsigned serves;
    enum haikyu_bot_profile bot;
};
extern const struct haikyu_character haikyu_characters[HAIKYU_CHARACTER_COUNT];

enum haikyu_sound {
    HAIKYU_SFX_CURSOR, HAIKYU_SFX_SELECT, HAIKYU_SFX_SCORE, HAIKYU_SFX_SET,
    HAIKYU_SFX_WIN, HAIKYU_SFX_HARD, HAIKYU_SFX_SOFT, HAIKYU_SFX_CROWD, HAIKYU_SOUND_COUNT,
};

struct haikyu_sound_asset { const char *id, *url; };
extern const struct haikyu_sound_asset haikyu_sound_assets[HAIKYU_SOUND_COUNT];

enum haikyu_match_phase { HAIKYU_SERVE_READY, HAIKYU_SERVE_TOSS, HAIKYU_RALLY, HAIKYU_POINT, HAIKYU_GAME_OVER };
enum haikyu_match_entity { HAIKYU_COURT_ENTITY, HAIKYU_NET_ENTITY, HAIKYU_LEFT_ENTITY,
                           HAIKYU_RIGHT_ENTITY, HAIKYU_BALL_ENTITY, HAIKYU_MATCH_ENTITY_COUNT };

struct haikyu_player_state {
    haikyu_number stamina;
    bool previous_action;
    unsigned serve_buffer;
};

struct haikyu_match {
    struct haikyu_game game;
    struct haikyu_entity entities[HAIKYU_MATCH_ENTITY_COUNT];
    struct haikyu_entity_def player_defs[HAIKYU_PLAYER_COUNT];
    const struct haikyu_character *characters[HAIKYU_PLAYER_COUNT];
    struct haikyu_player_state players[HAIKYU_PLAYER_COUNT];
    enum haikyu_match_phase phase;
    enum haikyu_player server, last_scorer;
    unsigned score[HAIKYU_PLAYER_COUNT], sets[HAIKYU_PLAYER_COUNT], rally_number, cheer_cooldown;
    haikyu_number toss_height;
    void *sound_data;
};

void haikyu_match_init(struct haikyu_match *match, enum haikyu_character_id left,
                       enum haikyu_character_id right, enum haikyu_player first_server,
                       void (*sound)(struct haikyu_game *, const char *), void *sound_data);
struct haikyu_entity *haikyu_match_player(struct haikyu_match *match, enum haikyu_player side);
bool haikyu_match_serve_window(const struct haikyu_match *match, enum haikyu_player side, enum haikyu_serve_type *type);
void haikyu_match_tick(struct haikyu_match *match, const struct haikyu_inputs *inputs);

#endif
