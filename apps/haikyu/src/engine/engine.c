#include <string.h>
#include "engine.h"

enum { MAX_FRAME_MS = 50, ACTION_RANGE_COOLDOWN = 15 };

void haikyu_clock_reset(struct haikyu_frame_clock *clock, haikyu_milliseconds now)
{
    *clock = (struct haikyu_frame_clock){.previous_time = now};
}

unsigned haikyu_clock_advance(struct haikyu_frame_clock *clock, haikyu_milliseconds now)
{
    if (now < clock->previous_time)
        return 0;
    haikyu_milliseconds elapsed = now - clock->previous_time;
    clock->previous_time = now;
    const haikyu_milliseconds max_elapsed = MAX_FRAME_MS * HAIKYU_NUMBER_ONE;
    if (elapsed > max_elapsed)
        elapsed = max_elapsed;
    /* 1000/60을 틱마다 반올림하면 시계가 밀리므로 누적 시간에 60을 곱한다. */
    const uint64_t tick = HAIKYU_MILLISECONDS_PER_SECOND * HAIKYU_NUMBER_ONE;
    uint64_t accumulated = clock->remainder + elapsed * HAIKYU_TICKS_PER_SECOND;
    clock->remainder = accumulated % tick;
    return accumulated / tick;
}

struct haikyu_entity *haikyu_scene_find(struct haikyu_scene *scene, unsigned id)
{
    for (size_t i = 0; i < scene->count; ++i)
        if (scene->entities[i].id == id)
            return &scene->entities[i];
    return NULL;
}

bool haikyu_scene_register(struct haikyu_scene *scene, struct haikyu_entity entity)
{
    if (!entity.definition)
        return false;
    struct haikyu_entity *slot = haikyu_scene_find(scene, entity.id);
    if (!slot) {
        if (scene->count >= scene->capacity)
            return false;
        slot = &scene->entities[scene->count++];
    }
    *slot = entity;
    return true;
}

bool haikyu_scene_remove(struct haikyu_scene *scene, unsigned id)
{
    struct haikyu_entity *slot = haikyu_scene_find(scene, id);
    if (!slot)
        return false;
    size_t remaining = --scene->count - (size_t)(slot - scene->entities);
    if (remaining)
        memmove(slot, slot + 1, remaining * sizeof *slot);
    return true;
}

const struct haikyu_action_def *haikyu_entity_action(const struct haikyu_entity *entity, enum haikyu_action action)
{
    return (unsigned)action < HAIKYU_ACTION_COUNT ? entity->definition->actions[action] : NULL;
}

static struct haikyu_entity *find_role(struct haikyu_scene *scene, enum haikyu_role role)
{
    for (size_t i = 0; i < scene->count; ++i)
        if (scene->entities[i].definition->role == role)
            return &scene->entities[i];
    return NULL;
}

void haikyu_game_play_sound(struct haikyu_game *game, const char *sound_id)
{
    if (game->handlers.play_sound)
        game->handlers.play_sound(game, sound_id);
}

static void apply_action(struct haikyu_entity *entity, const struct haikyu_transition *transition)
{
    const struct haikyu_action_def *action = haikyu_entity_action(entity, transition->action);
    if (action) {
        entity->state.action = transition->action;
        entity->state.action_tick = 0;
        entity->state.action_duration = action->duration;
        entity->state.velocity = haikyu_vec_add(entity->state.velocity, transition->delta_velocity);
    }
}

static void tick_player(struct haikyu_game *game, struct haikyu_entity *player,
                         const struct haikyu_inputs *inputs, const struct haikyu_entity *net)
{
    struct haikyu_entity_state *state = &player->state;
    const struct haikyu_entity_def *definition = player->definition;
    ++state->action_tick;
    if (state->action_duration && state->action_tick >= state->action_duration) {
        const struct haikyu_inputs idle_inputs = {.buttons = {0}};
        struct haikyu_transition fallback = {0};
        if (!game->handlers.resolve_action || !game->handlers.resolve_action(game, player, &idle_inputs, &fallback))
            fallback = (struct haikyu_transition){.action = HAIKYU_ACTION_IDLE};
        apply_action(player, &fallback);
    }
    struct haikyu_transition transition = {0};
    if (game->handlers.resolve_action && game->handlers.resolve_action(game, player, inputs, &transition)) {
        apply_action(player, &transition);
        for (size_t i = 0; i < transition.sound_count; ++i)
            haikyu_game_play_sound(game, transition.sounds[i]);
    }

    haikyu_number gravity = definition->gravity;
    haikyu_number threshold = definition->apex_threshold;
    if (state->velocity.y > -threshold && state->velocity.y < threshold &&
        state->position.y < HAIKYU_VIEW_HEIGHT * HAIKYU_NUMBER_ONE)
        gravity = (int64_t)gravity * 2 / 5;
    state->velocity.y -= gravity;
    state->position = haikyu_vec_add(state->position, state->velocity);

    state->on_ground = state->position.y <= 0;
    if (state->on_ground) {
        state->position.y = 0;
        state->velocity.y = 0;
    }
    haikyu_number half_width = definition->size.x / 2;
    haikyu_number left = half_width;
    haikyu_number right = game->court.width - half_width;
    if (net) {
        haikyu_number margin = net->definition->size.x / 2 + half_width;
        if (definition->side == HAIKYU_PLAYER_LEFT)
            right = net->state.position.x - margin;
        else
            left = net->state.position.x + margin;
    }
    if (state->position.x > right)
        state->position.x = right;
    if (state->position.x < left)
        state->position.x = left;
}

static size_t get_bodies(const struct haikyu_entity *entity, const struct haikyu_action_def *action,
                          struct haikyu_body bodies[HAIKYU_BODY_CAPACITY])
{
    if (!action || !action->hitboxes)
        return 0;
    const struct haikyu_entity_state *state = &entity->state;
    haikyu_number progress = state->action_duration ? haikyu_ratio(state->action_tick, state->action_duration) : 0;
    size_t count = action->hitboxes(entity, progress, state->facing, bodies);
    return count < HAIKYU_BODY_CAPACITY ? count : HAIKYU_BODY_CAPACITY;
}

static struct haikyu_body extend_arm(struct haikyu_body body, const struct haikyu_entity *player)
{
    enum haikyu_action action = player->state.action;
    haikyu_number length = player->definition->arm_length;
    if (length <= 0 || (action != HAIKYU_ACTION_BLOCK && action != HAIKYU_ACTION_DIVE) ||
        !haikyu_capsule_is_vertical(&body))
        return body;

    body.length += length;
    if (action == HAIKYU_ACTION_BLOCK) {
        body.center.y += length / 2;
    } else {
        body.angle = 0;
        body.center.x += player->state.facing * (length / 2);
    }
    return body;
}

static bool hit_compound(const struct haikyu_body *ball, const struct haikyu_entity *other,
                          const struct haikyu_body *bodies, size_t body_count, struct haikyu_hit *hit)
{
    *hit = (struct haikyu_hit){.normal = {0, 0}, .depth = 0};
    for (size_t i = 0; i < body_count; ++i) {
        struct haikyu_body body = haikyu_resolve_body(other->state.position, bodies[i]);
        if (other->definition->role == HAIKYU_ROLE_PLAYER)
            body = extend_arm(body, other);
        struct haikyu_hit candidate;
        if (haikyu_detect_bodies(ball, &body, &candidate) && candidate.depth > hit->depth)
            *hit = candidate;
    }
    hit->normal.x = -hit->normal.x;
    hit->normal.y = -hit->normal.y;
    return hit->depth > 0;
}

static void reflect_ball(struct haikyu_entity *ball, struct haikyu_vec surface_velocity, struct haikyu_hit contact)
{
    haikyu_resolve_collision(&ball->state.velocity, ball->definition->restitution, &surface_velocity, 0, contact.normal);
    ball->state.position = haikyu_vec_add(ball->state.position, haikyu_vec_scale(contact.normal, contact.depth));
}

static void emit_ball_event(struct haikyu_game *game, struct haikyu_ball_event event)
{
    if (game->handlers.ball_event)
        game->handlers.ball_event(game, &event);
}

static bool ball_in_action_range(const struct haikyu_entity *ball, const struct haikyu_entity *player,
                                 const struct haikyu_action_def *action, const struct haikyu_body *bodies, size_t count)
{
    const struct haikyu_entity_state *state = &player->state;
    struct haikyu_vec ball_position = ball->state.position;
    if (state->action == HAIKYU_ACTION_RECEIVE && action->action_range.radius > 0) {
        struct haikyu_vec center = haikyu_vec_add(state->position, action->action_range.center);
        return haikyu_point_in_circle(ball_position, center, action->action_range.radius);
    }
    if ((state->action != HAIKYU_ACTION_SPIKE && state->action != HAIKYU_ACTION_SKILL) ||
        player->definition->arm_length <= 0 ||
        (int64_t)(ball_position.x - state->position.x) * state->facing <= 0)
        return false;
    for (size_t i = 0; i < count; ++i) {
        if (!bodies[i].is_arm)
            continue;
        struct haikyu_body arm = haikyu_resolve_body(state->position, bodies[i]);
        struct haikyu_vec axis = haikyu_capsule_half_axis(&arm);
        if (axis.y < 0)
            axis = haikyu_vec_scale(axis, -HAIKYU_NUMBER_ONE);
        struct haikyu_vec tip = haikyu_vec_add(arm.center, axis);
        return ball_position.y > tip.y && haikyu_point_in_circle(ball_position, tip, player->definition->arm_length);
    }
    return false;
}

static void hit_player(struct haikyu_game *game, struct haikyu_entity *ball, struct haikyu_body ball_body,
                        struct haikyu_entity *player)
{
    if (player->state.no_ball_collide)
        return;
    const struct haikyu_action_def *action = haikyu_entity_action(player, player->state.action);
    struct haikyu_body bodies[HAIKYU_BODY_CAPACITY];
    size_t count = get_bodies(player, action, bodies);
    if (!action || !action->hitboxes)
        return;

    struct haikyu_body resolved = haikyu_resolve_body(ball->state.position, ball_body);
    struct haikyu_hit contact;
    if (hit_compound(&resolved, player, bodies, count, &contact)) {
        reflect_ball(ball, player->state.velocity, contact);
        emit_ball_event(game, (struct haikyu_ball_event){
            .type = HAIKYU_BALL_PLAYER, .ball = ball, .other = player, .contact = contact,
        });
    }
    if (!ball->state.action_range_cooldown && ball_in_action_range(ball, player, action, bodies, count)) {
        emit_ball_event(game, (struct haikyu_ball_event){
            .type = HAIKYU_BALL_ACTION_RANGE, .ball = ball, .other = player,
        });
        ball->state.action_range_cooldown = ACTION_RANGE_COOLDOWN;
    }
}

static void tick_ball(struct haikyu_game *game, struct haikyu_entity *ball, struct haikyu_entity *net)
{
    ball->state.velocity.y -= ball->definition->gravity;
    ball->state.position = haikyu_vec_add(ball->state.position, ball->state.velocity);
    struct haikyu_body ball_bodies[HAIKYU_BODY_CAPACITY];
    if (!get_bodies(ball, haikyu_entity_action(ball, HAIKYU_ACTION_DEFAULT), ball_bodies))
        return;

    const struct haikyu_vec stationary = {0};
    struct haikyu_body resolved = haikyu_resolve_body(ball->state.position, ball_bodies[0]);
    struct haikyu_boundary_hit hits[HAIKYU_BOUNDARY_COUNT];
    size_t count = haikyu_detect_boundaries(&resolved, game->court, hits);
    for (size_t i = 0; i < count; ++i) {
        struct haikyu_boundary_hit hit = hits[i];
        reflect_ball(ball, stationary, hit.contact);
        emit_ball_event(game, (struct haikyu_ball_event){
            .type = hit.side == HAIKYU_BOTTOM ? HAIKYU_BALL_FLOOR : HAIKYU_BALL_WALL,
            .ball = ball, .boundary = hit.side, .contact = hit.contact,
            .court_side = ball->state.position.x < game->court.width / 2 ? HAIKYU_PLAYER_LEFT : HAIKYU_PLAYER_RIGHT,
        });
    }
    if (net) {
        struct haikyu_body net_bodies[HAIKYU_BODY_CAPACITY];
        size_t net_count = get_bodies(net, haikyu_entity_action(net, HAIKYU_ACTION_DEFAULT), net_bodies);
        struct haikyu_hit contact;
        resolved = haikyu_resolve_body(ball->state.position, ball_bodies[0]);
        if (hit_compound(&resolved, net, net_bodies, net_count, &contact)) {
            reflect_ball(ball, stationary, contact);
            emit_ball_event(game, (struct haikyu_ball_event){
                .type = HAIKYU_BALL_NET, .ball = ball, .other = net, .contact = contact,
            });
        }
    }
    if (ball->state.action_range_cooldown)
        --ball->state.action_range_cooldown;
    for (size_t i = 0; i < game->scene.count; ++i) {
        struct haikyu_entity *entity = &game->scene.entities[i];
        if (entity->definition->role == HAIKYU_ROLE_PLAYER)
            hit_player(game, ball, ball_bodies[0], entity);
    }
}

void haikyu_game_tick(struct haikyu_game *game, const struct haikyu_inputs *inputs)
{
    struct haikyu_entity *net = find_role(&game->scene, HAIKYU_ROLE_NET);
    for (size_t i = 0; i < game->scene.count; ++i) {
        struct haikyu_entity *entity = &game->scene.entities[i];
        if (entity->definition->role == HAIKYU_ROLE_PLAYER)
            tick_player(game, entity, inputs, net);
    }
    struct haikyu_entity *ball = find_role(&game->scene, HAIKYU_ROLE_BALL);
    if (ball)
        tick_ball(game, ball, net);
    if (game->handlers.after_tick)
        game->handlers.after_tick(game);
}
