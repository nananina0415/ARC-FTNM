#ifndef HAIKYU_ENGINE_H
#define HAIKYU_ENGINE_H

#include "input.h"
#include "physics.h"

enum { HAIKYU_TICKS_PER_SECOND = 60, HAIKYU_MILLISECONDS_PER_SECOND = 1000 };
enum { HAIKYU_VIEW_WIDTH = 800, HAIKYU_VIEW_HEIGHT = 450, HAIKYU_FLOOR_OFFSET = 60 };
enum { HAIKYU_BODY_CAPACITY = 3 };

struct haikyu_frame_clock {
    haikyu_milliseconds previous_time;
    uint64_t remainder;
};

void haikyu_clock_reset(struct haikyu_frame_clock *clock, haikyu_milliseconds now);
unsigned haikyu_clock_advance(struct haikyu_frame_clock *clock, haikyu_milliseconds now);

enum haikyu_action {
    HAIKYU_ACTION_DEFAULT, HAIKYU_ACTION_IDLE, HAIKYU_ACTION_RUN, HAIKYU_ACTION_JUMP,
    HAIKYU_ACTION_SPIKE, HAIKYU_ACTION_SKILL, HAIKYU_ACTION_BLOCK, HAIKYU_ACTION_DIVE,
    HAIKYU_ACTION_RECEIVE_READY, HAIKYU_ACTION_RECEIVE, HAIKYU_ACTION_SERVE, HAIKYU_ACTION_SERVE_HIT,
    HAIKYU_ACTION_COUNT
};

enum haikyu_role { HAIKYU_ROLE_DECORATION, HAIKYU_ROLE_PLAYER, HAIKYU_ROLE_BALL, HAIKYU_ROLE_NET };
enum haikyu_layer { HAIKYU_LAYER_BACKGROUND, HAIKYU_LAYER_ENTITY, HAIKYU_LAYER_UI, HAIKYU_LAYER_COUNT };

struct haikyu_frames { unsigned start, count; };
struct haikyu_sprites {
    struct haikyu_frames right, left;
    bool directional;
};

struct haikyu_entity;
/* 몸체 세 개는 머리·몸통·팔에 해당한다. 좌표는 엔티티 원점 기준이다. */
typedef size_t (*haikyu_get_hitboxes)(const struct haikyu_entity *entity, haikyu_number progress,
                                      int facing, struct haikyu_body bodies[HAIKYU_BODY_CAPACITY]);

struct haikyu_action_def {
    unsigned duration, frame_ms;
    struct haikyu_sprites sprites;
    haikyu_get_hitboxes hitboxes;
    struct haikyu_body action_range;
};

struct haikyu_entity_def {
    enum haikyu_role role;
    enum haikyu_layer layer;
    enum haikyu_player side;
    bool centered, flip_vertical;
    const char *asset_id;
    struct haikyu_vec size;
    haikyu_number gravity, restitution, apex_threshold, arm_length;
    const struct haikyu_action_def *actions[HAIKYU_ACTION_COUNT];
    const void *data;
};

struct haikyu_entity_state {
    struct haikyu_vec position, velocity;
    enum haikyu_action action;
    unsigned action_tick, action_duration;
    int facing;
    bool on_ground, no_ball_collide;
    unsigned action_range_cooldown;
};

struct haikyu_entity {
    unsigned id;
    const struct haikyu_entity_def *definition;
    struct haikyu_entity_state state;
};

/* 엔티티 저장소와 정의는 호출자가 소유한다. 등록·삭제는 틱과 렌더링 사이에 한다. */
struct haikyu_scene {
    struct haikyu_entity *entities;
    size_t count, capacity;
};

bool haikyu_scene_register(struct haikyu_scene *scene, struct haikyu_entity entity);
bool haikyu_scene_remove(struct haikyu_scene *scene, unsigned id);
struct haikyu_entity *haikyu_scene_find(struct haikyu_scene *scene, unsigned id);
const struct haikyu_action_def *haikyu_entity_action(const struct haikyu_entity *entity, enum haikyu_action action);

struct haikyu_transition {
    enum haikyu_action action;
    struct haikyu_vec delta_velocity;
    const char *const *sounds;
    size_t sound_count;
};

enum haikyu_ball_event_type {
    HAIKYU_BALL_FLOOR, HAIKYU_BALL_WALL, HAIKYU_BALL_NET, HAIKYU_BALL_PLAYER, HAIKYU_BALL_ACTION_RANGE
};

struct haikyu_ball_event {
    enum haikyu_ball_event_type type;
    struct haikyu_entity *ball;
    struct haikyu_entity *other;
    enum haikyu_player court_side;
    enum haikyu_boundary boundary;
    struct haikyu_hit contact;
};

struct haikyu_game;
struct haikyu_game_handlers {
    bool (*resolve_action)(struct haikyu_game *game, struct haikyu_entity *player,
                           const struct haikyu_inputs *inputs, struct haikyu_transition *transition);
    void (*ball_event)(struct haikyu_game *game, const struct haikyu_ball_event *event);
    void (*after_tick)(struct haikyu_game *game);
    void (*play_sound)(struct haikyu_game *game, const char *sound_id);
};

struct haikyu_game {
    struct haikyu_scene scene;
    struct haikyu_court court;
    struct haikyu_game_handlers handlers;
    void *rules_data;
};

/* 단일 루프에서 틱을 끝낸 뒤 렌더러가 동일한 상태를 읽는다. */
void haikyu_game_tick(struct haikyu_game *game, const struct haikyu_inputs *inputs);
void haikyu_game_play_sound(struct haikyu_game *game, const char *sound_id);

#endif
