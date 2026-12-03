#include "match.h"

enum { SERVE_OFFSET = 30, TOSS_SPEED = 12, JUMP_SPEED = 13, DIVE_SPEED = 18,
       SERVE_BUFFER_TICKS = 20, ACTION_RANGE_TICKS = 15, CHEER_COOLDOWN = 300 };
enum { BALL_GRAVITY = HAIKYU_FIXED(1, 20), TOSS_EXTRA_GRAVITY = HAIKYU_FIXED(1, 5),
       PLAYER_GRAVITY = HAIKYU_FIXED(1, 2), BALL_RESTITUTION = HAIKYU_FIXED(9, 10) };

const struct haikyu_character haikyu_characters[HAIKYU_CHARACTER_COUNT] = {
    [HINATA] = {"hinata", "히나타 쇼요", "/asset/character/히나타쇼요.png",
                HAIKYU_PX(7), HAIKYU_NUMBER_ONE, HAIKYU_FIXED(85, 100), HAIKYU_PX(160),
                HAIKYU_UNDERHAND, HAIKYU_BOT_ATTACK},
    [KAGEYAMA] = {"kageyama", "카게야마 토비오", "/asset/character/카게야마토비오.png",
                  HAIKYU_PX(5), HAIKYU_NUMBER_ONE, HAIKYU_NUMBER_ONE, HAIKYU_PX(120),
                  HAIKYU_UNDERHAND | HAIKYU_OVERHAND | HAIKYU_JUMP_SERVE, HAIKYU_BOT_RALLY},
    [ASAHI] = {"asahi", "아즈마네 아사히", "/asset/character/아즈마네아사히.png",
               HAIKYU_PX(3), HAIKYU_FIXED(13, 10), HAIKYU_FIXED(12, 10), HAIKYU_PX(80),
               HAIKYU_UNDERHAND | HAIKYU_OVERHAND | HAIKYU_JUMP_SERVE, HAIKYU_BOT_ATTACK},
    [NISHINOYA] = {"nishinoya", "니시노야 유", "/asset/character/니시노야유.png",
                   HAIKYU_PX(7), HAIKYU_FIXED(3, 4), HAIKYU_FIXED(85, 100), HAIKYU_PX(160),
                   HAIKYU_UNDERHAND, HAIKYU_BOT_DEFENSE},
    [TSUKISHIMA] = {"tsukishima", "츠키시마 케이", "/asset/character/츠키시마케이.png",
                    HAIKYU_PX(5), HAIKYU_NUMBER_ONE, HAIKYU_FIXED(12, 10), HAIKYU_PX(80),
                    HAIKYU_UNDERHAND | HAIKYU_OVERHAND, HAIKYU_BOT_RALLY},
};

const struct haikyu_sound_asset haikyu_sound_assets[HAIKYU_SOUND_COUNT] = {
    [HAIKYU_SFX_CURSOR] = {"sfx_cursor", "/asset/sound/선택창커서움직임.mp3"},
    [HAIKYU_SFX_SELECT] = {"sfx_select", "/asset/sound/선택.mp3"},
    [HAIKYU_SFX_SCORE] = {"sfx_score", "/asset/sound/득점.mp3"},
    [HAIKYU_SFX_SET] = {"sfx_setwon", "/asset/sound/세트승리.mp3"},
    [HAIKYU_SFX_WIN] = {"sfx_win", "/asset/sound/승리.mp3"},
    [HAIKYU_SFX_HARD] = {"sfx_ball_hard", "/asset/sound/공튀기는소리(hard).mp3"},
    [HAIKYU_SFX_SOFT] = {"sfx_ball_soft", "/asset/sound/공튀기는소리(soft).mp3"},
    [HAIKYU_SFX_CROWD] = {"sfx_crowd", "/asset/sound/함성.wav"},
};

static haikyu_number absolute(haikyu_number value) { return value < 0 ? -value : value; }
static enum haikyu_player other_side(enum haikyu_player side) { return side ^ 1; }
static int net_direction(enum haikyu_player side) { return side == HAIKYU_PLAYER_LEFT ? 1 : -1; }

static void sound(struct haikyu_match *match, enum haikyu_sound id)
{
    haikyu_game_play_sound(&match->game, haikyu_sound_assets[id].id);
}

static size_t player_hitboxes(const struct haikyu_entity *entity, haikyu_number progress,
                               int facing, struct haikyu_body bodies[HAIKYU_BODY_CAPACITY])
{
    const struct haikyu_character *character = entity->definition->data;
    haikyu_number scale = character->physique;
    bodies[0] = (struct haikyu_body){.shape = HAIKYU_CIRCLE, .center = {0, 56 * scale}, .radius = 14 * scale};
    bodies[1] = (struct haikyu_body){.shape = HAIKYU_CAPSULE, .center = {0, 32 * scale},
                                     .radius = 16 * scale, .length = 40 * scale, .angle = HAIKYU_HALF_PI};
    if (entity->state.action != HAIKYU_ACTION_SPIKE)
        return 2;
    haikyu_number start = facing > 0 ? HAIKYU_PI * 65 / 100 : HAIKYU_PI * 35 / 100;
    haikyu_number end = facing > 0 ? -HAIKYU_PI / 10 : HAIKYU_PI * 11 / 10;
    bodies[2] = (struct haikyu_body){
        .shape = HAIKYU_CAPSULE, .center = {facing * 12 * scale, haikyu_multiply(HAIKYU_FIXED(464, 10), scale)},
        .radius = 10 * scale, .length = 28 * scale, .angle = start + haikyu_multiply(end - start, progress), .is_arm = true,
    };
    return 3;
}

#define ACTION(duration_ticks, frame_time, right_index, left_index, frames) \
    { .duration = (duration_ticks), .frame_ms = (frame_time), .hitboxes = player_hitboxes, \
      .sprites = {.right = {(right_index), (frames)}, .left = {(left_index), (frames)}, .directional = true} }

static const struct haikyu_action_def player_actions[HAIKYU_ACTION_COUNT] = {
    [HAIKYU_ACTION_IDLE] = ACTION(0, 0, 0, 1, 1),
    [HAIKYU_ACTION_RUN] = ACTION(0, 150, 2, 4, 2),
    [HAIKYU_ACTION_JUMP] = ACTION(0, 0, 6, 7, 1),
    [HAIKYU_ACTION_SPIKE] = ACTION(10, 0, 16, 18, 2),
    [HAIKYU_ACTION_BLOCK] = ACTION(50, 0, 8, 9, 1),
    [HAIKYU_ACTION_DIVE] = ACTION(35, 0, 20, 21, 1),
    [HAIKYU_ACTION_RECEIVE_READY] = ACTION(0, 0, 14, 15, 1),
    [HAIKYU_ACTION_RECEIVE] = ACTION(17, 0, 14, 15, 1),
    [HAIKYU_ACTION_SERVE] = ACTION(0, 0, 10, 12, 1),
    [HAIKYU_ACTION_SERVE_HIT] = ACTION(8, 0, 11, 13, 1),
};
#undef ACTION

static size_t court_hitbox(const struct haikyu_entity *entity, haikyu_number progress,
                            int facing, struct haikyu_body bodies[HAIKYU_BODY_CAPACITY])
{
    (void)progress;
    (void)facing;
    if (entity->definition->role == HAIKYU_ROLE_NET) {
        bodies[0] = (struct haikyu_body){
            .shape = HAIKYU_CAPSULE, .center = {0, HAIKYU_PX(HAIKYU_NET_HEIGHT / 2 - HAIKYU_FLOOR_OFFSET)},
            .radius = HAIKYU_PX(5), .length = HAIKYU_PX(HAIKYU_NET_HEIGHT), .angle = HAIKYU_HALF_PI,
        };
    } else {
        bodies[0] = (struct haikyu_body){.shape = HAIKYU_CIRCLE, .radius = HAIKYU_PX(HAIKYU_BALL_RADIUS)};
    }
    return 1;
}

static const struct haikyu_action_def static_action = {.hitboxes = court_hitbox};
static const struct haikyu_entity_def scene_definitions[HAIKYU_MATCH_ENTITY_COUNT] = {
    [HAIKYU_COURT_ENTITY] = {.layer = HAIKYU_LAYER_BACKGROUND, .asset_id = "court",
                             .size = {HAIKYU_PX(HAIKYU_VIEW_WIDTH), HAIKYU_PX(HAIKYU_VIEW_HEIGHT)}},
    [HAIKYU_NET_ENTITY] = {.role = HAIKYU_ROLE_NET, .layer = HAIKYU_LAYER_BACKGROUND, .asset_id = "net",
                           .size = {HAIKYU_PX(20), HAIKYU_PX(HAIKYU_NET_HEIGHT)},
                           .actions = {[HAIKYU_ACTION_DEFAULT] = &static_action}},
    [HAIKYU_BALL_ENTITY] = {.role = HAIKYU_ROLE_BALL, .layer = HAIKYU_LAYER_ENTITY, .asset_id = "ball", .centered = true,
                            .size = {HAIKYU_PX(2 * HAIKYU_BALL_RADIUS), HAIKYU_PX(2 * HAIKYU_BALL_RADIUS)},
                            .gravity = BALL_GRAVITY, .restitution = BALL_RESTITUTION,
                            .actions = {[HAIKYU_ACTION_DEFAULT] = &static_action}},
};

struct haikyu_entity *haikyu_match_player(struct haikyu_match *match, enum haikyu_player side)
{
    return &match->entities[side == HAIKYU_PLAYER_LEFT ? HAIKYU_LEFT_ENTITY : HAIKYU_RIGHT_ENTITY];
}

static void attach_ball(struct haikyu_match *match)
{
    const struct haikyu_entity *server = haikyu_match_player(match, match->server);
    struct haikyu_entity_state *ball = &match->entities[HAIKYU_BALL_ENTITY].state;
    ball->position = haikyu_vec_add(server->state.position,
        (struct haikyu_vec){net_direction(match->server) * HAIKYU_PX(SERVE_OFFSET), HAIKYU_PX(HAIKYU_PLAYER_SIZE)});
    ball->velocity = (struct haikyu_vec){0, 0};
}

static void begin_rally(struct haikyu_match *match, enum haikyu_player server)
{
    match->server = server;
    match->phase = HAIKYU_SERVE_READY;
    match->cheer_cooldown = 0;
    for (enum haikyu_player side = HAIKYU_PLAYER_LEFT; side < HAIKYU_PLAYER_COUNT; ++side) {
        bool left = side == HAIKYU_PLAYER_LEFT;
        unsigned x_percent = side == server ? (left ? 8 : 92) : (left ? 25 : 75);
        struct haikyu_entity *player = haikyu_match_player(match, side);
        player->state = (struct haikyu_entity_state){
            .position = {HAIKYU_FIXED(HAIKYU_VIEW_WIDTH * x_percent, 100), 0}, .action = HAIKYU_ACTION_IDLE,
            .on_ground = true, .no_ball_collide = side == server, .facing = net_direction(side),
        };
        match->players[side].previous_action = false;
        match->players[side].serve_buffer = 0;
    }
    match->entities[HAIKYU_BALL_ENTITY].state.action_range_cooldown = 0;
    attach_ball(match);
}

static haikyu_number fraction(haikyu_number numerator, haikyu_number denominator)
{
    if (numerator <= 0 || denominator <= 0)
        return 0;
    return numerator >= denominator ? HAIKYU_NUMBER_ONE : haikyu_ratio(numerator, denominator);
}

static bool serve_window(const struct haikyu_match *match, enum haikyu_player side, enum haikyu_serve_type *type)
{
    const struct haikyu_entity *player = &match->entities[side == HAIKYU_PLAYER_LEFT ? HAIKYU_LEFT_ENTITY : HAIKYU_RIGHT_ENTITY];
    const struct haikyu_vec ball = match->entities[HAIKYU_BALL_ENTITY].state.position;
    haikyu_number dx = (ball.x - player->state.position.x) * net_direction(side);
    haikyu_number head = player->state.position.y + player->definition->size.y;
    bool overhand = ball.y >= head;
    if (dx <= 0 || dx > HAIKYU_PX(HAIKYU_ARM_LENGTH) || ball.y > head + player->definition->arm_length ||
        ball.y < player->state.position.y || (!player->state.on_ground && !overhand))
        return false;
    enum haikyu_serve_type available = !player->state.on_ground ? HAIKYU_JUMP_SERVE :
                                      overhand ? HAIKYU_OVERHAND : HAIKYU_UNDERHAND;
    if (!(match->characters[side]->serves & available))
        return false;
    *type = available;
    return true;
}

static bool hit_serve(struct haikyu_match *match, struct haikyu_entity *player)
{
    enum haikyu_serve_type type;
    if (!serve_window(match, match->server, &type))
        return false;
    struct haikyu_entity_state *ball = &match->entities[HAIKYU_BALL_ENTITY].state;
    haikyu_number power = match->characters[match->server]->power;
    haikyu_number speed = haikyu_multiply(HAIKYU_PX(10) + 8 * fraction(ball->position.y, match->toss_height), power);
    struct haikyu_vec aim;
    if (type == HAIKYU_JUMP_SERVE)
        aim = (struct haikyu_vec){HAIKYU_FIXED(97, 100), HAIKYU_FIXED(-1, 5)};
    else if (type == HAIKYU_OVERHAND)
        aim = (struct haikyu_vec){HAIKYU_FIXED(92, 100), HAIKYU_FIXED(2, 5)};
    else {
        haikyu_number head = player->state.position.y + player->definition->size.y;
        haikyu_number angle = (int64_t)(HAIKYU_PX(30) + 50 * fraction(ball->position.y, head)) * HAIKYU_PI /
                              HAIKYU_PX(180);
        aim = haikyu_angle_direction(angle);
    }
    aim.x *= net_direction(match->server);
    ball->velocity = haikyu_vec_scale(aim, speed);
    player->state.no_ball_collide = false;
    match->phase = HAIKYU_RALLY;
    return true;
}

static bool action(struct haikyu_transition *transition, enum haikyu_action type, haikyu_number jump)
{
    *transition = (struct haikyu_transition){.action = type, .delta_velocity.y = jump};
    return true;
}

static void change_stamina(struct haikyu_match *match, enum haikyu_player side, haikyu_number delta)
{
    haikyu_number maximum = match->characters[side]->stamina;
    haikyu_number value = match->players[side].stamina + delta;
    match->players[side].stamina = value < 0 ? 0 : value > maximum ? maximum : value;
}

static bool serve_action(struct haikyu_match *match, struct haikyu_entity *player, unsigned buttons,
                          struct haikyu_transition *transition)
{
    struct haikyu_player_state *runtime = &match->players[match->server];
    struct haikyu_entity_state *state = &player->state;
    state->velocity.x = 0;
    change_stamina(match, match->server, HAIKYU_FIXED(1, 10));
    bool held = (buttons & HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_ACTION)) != 0;
    bool pressed = held && !runtime->previous_action;
    runtime->previous_action = held;
    if (pressed && match->phase == HAIKYU_SERVE_READY) {
        struct haikyu_entity_state *ball = &match->entities[HAIKYU_BALL_ENTITY].state;
        ball->velocity = (struct haikyu_vec){0, HAIKYU_PX(TOSS_SPEED)};
        match->toss_height = ball->position.y + haikyu_ratio(HAIKYU_PX(TOSS_SPEED * TOSS_SPEED),
                                                           2 * (BALL_GRAVITY + TOSS_EXTRA_GRAVITY));
        match->phase = HAIKYU_SERVE_TOSS;
        sound(match, HAIKYU_SFX_SOFT);
        return action(transition, HAIKYU_ACTION_SERVE, 0);
    }
    if (match->phase == HAIKYU_SERVE_TOSS) {
        if (pressed)
            runtime->serve_buffer = SERVE_BUFFER_TICKS;
        if (runtime->serve_buffer) {
            --runtime->serve_buffer;
            if (hit_serve(match, player)) {
                runtime->serve_buffer = 0;
                sound(match, HAIKYU_SFX_HARD);
                return action(transition, HAIKYU_ACTION_SERVE_HIT, 0);
            }
        }
        if (match->characters[match->server]->serves & HAIKYU_JUMP_SERVE) {
            if ((buttons & HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_UP)) && state->on_ground)
                return action(transition, HAIKYU_ACTION_JUMP, HAIKYU_PX(JUMP_SPEED));
            if (!state->on_ground)
                return false;
        }
    }
    return state->action != HAIKYU_ACTION_SERVE && action(transition, HAIKYU_ACTION_SERVE, 0);
}

static bool receive_action(struct haikyu_match *match, struct haikyu_entity *player, bool held,
                           struct haikyu_transition *transition)
{
    struct haikyu_entity_state *state = &player->state;
    enum haikyu_player side = player->definition->side;
    state->velocity.x = 0;
    change_stamina(match, side, HAIKYU_FIXED(1, 10));
    if (!held || !state->on_ground)
        return action(transition, HAIKYU_ACTION_IDLE, 0);
    struct haikyu_entity_state *ball = &match->entities[HAIKYU_BALL_ENTITY].state;
    haikyu_number dx = ball->position.x - state->position.x, dy = ball->position.y - state->position.y;
    if (absolute(dx) > HAIKYU_PX(DIVE_SPEED * 5) || dy < 0 || dy > player->definition->size.y)
        return false;

    state->facing = dx < 0 ? -1 : 1;
    state->position.x = ball->position.x - state->facing * (HAIKYU_PX(HAIKYU_BALL_RADIUS + 5) + player->definition->size.x / 2);
    state->velocity = (struct haikyu_vec){0, 0};
    ball->velocity = (struct haikyu_vec){0, HAIKYU_PX(10)};
    ball->action_range_cooldown = ACTION_RANGE_TICKS;
    change_stamina(match, side, -HAIKYU_PX(16));
    sound(match, HAIKYU_SFX_SOFT);
    return action(transition, HAIKYU_ACTION_RECEIVE, 0);
}

static bool resolve_action(struct haikyu_game *game, struct haikyu_entity *player,
                           const struct haikyu_inputs *inputs, struct haikyu_transition *transition)
{
    struct haikyu_match *match = game->rules_data;
    struct haikyu_entity_state *state = &player->state;
    enum haikyu_player side = player->definition->side;
    unsigned buttons = inputs->buttons[side];
    bool on_ground = state->on_ground;
    bool locked = state->action_duration && state->action_tick < state->action_duration;
    if ((match->phase == HAIKYU_SERVE_READY || match->phase == HAIKYU_SERVE_TOSS) && match->server == side)
        return serve_action(match, player, buttons, transition);
    unsigned technique = HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOUBLE_UP) |
                         HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOUBLE_LEFT) | HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOUBLE_RIGHT);
    if (state->action == HAIKYU_ACTION_RECEIVE_READY && !(buttons & technique))
        return receive_action(match, player, buttons & HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOWN), transition);
    if (state->action == HAIKYU_ACTION_DIVE)
        state->velocity.x = haikyu_multiply(state->velocity.x, HAIKYU_FIXED(92, 100));
    if (state->action == HAIKYU_ACTION_BLOCK && !on_ground && locked && state->velocity.y < 0)
        state->velocity.y += PLAYER_GRAVITY / 10;
    if (locked)
        return false;

    bool block = buttons & HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOUBLE_UP);
    if (block && state->action == HAIKYU_ACTION_JUMP) {
        change_stamina(match, side, -HAIKYU_PX(3));
        return action(transition, HAIKYU_ACTION_BLOCK, 0);
    }
    if (on_ground && (buttons & (HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOUBLE_LEFT) | HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOUBLE_RIGHT)))) {
        change_stamina(match, side, -HAIKYU_PX(16));
        state->facing = buttons & HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOUBLE_LEFT) ? -1 : 1;
        state->velocity.x = state->facing * HAIKYU_PX(DIVE_SPEED);
        return action(transition, HAIKYU_ACTION_DIVE, HAIKYU_PX(3));
    }
    if (block && on_ground) {
        change_stamina(match, side, -HAIKYU_PX(3));
        return action(transition, HAIKYU_ACTION_BLOCK, HAIKYU_FIXED(91, 10));
    }
    if (buttons & HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_ACTION)) {
        change_stamina(match, side, -HAIKYU_PX(10));
        return action(transition, HAIKYU_ACTION_SPIKE, 0);
    }
    if (on_ground && (buttons & HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOWN)))
        return action(transition, HAIKYU_ACTION_RECEIVE_READY, 0);
    if (on_ground && (buttons & HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_UP))) {
        change_stamina(match, side, -HAIKYU_PX(8));
        return action(transition, HAIKYU_ACTION_JUMP, HAIKYU_PX(JUMP_SPEED));
    }
    if (on_ground && (state->action == HAIKYU_ACTION_JUMP || state->action == HAIKYU_ACTION_BLOCK ||
                       state->action == HAIKYU_ACTION_DIVE)) {
        state->velocity.x = 0;
        return action(transition, HAIKYU_ACTION_IDLE, 0);
    }

    bool left = (buttons & HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_LEFT)) != 0;
    bool right = (buttons & HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_RIGHT)) != 0;
    if (left || right) {
        const struct haikyu_character *character = match->characters[side];
        haikyu_number ratio = fraction(match->players[side].stamina, character->stamina);
        if (ratio < HAIKYU_FIXED(2, 5))
            ratio = HAIKYU_FIXED(2, 5);
        change_stamina(match, side, HAIKYU_FIXED(3, 100));
        state->facing = left ? -1 : 1;
        state->velocity.x = state->facing * haikyu_multiply(character->speed, ratio);
        return state->action != HAIKYU_ACTION_RUN && action(transition, HAIKYU_ACTION_RUN, 0);
    }
    if (state->action == HAIKYU_ACTION_RUN) {
        state->velocity.x = 0;
        return action(transition, HAIKYU_ACTION_IDLE, 0);
    }
    if (state->action == HAIKYU_ACTION_RECEIVE_READY)
        return action(transition, HAIKYU_ACTION_IDLE, 0);
    if (state->action == HAIKYU_ACTION_IDLE) {
        state->velocity.x = 0;
        change_stamina(match, side, HAIKYU_FIXED(1, 10));
    }
    return false;
}

static struct haikyu_vec normalize(struct haikyu_vec vector)
{
    haikyu_number length = haikyu_vec_length(vector);
    return length ? (struct haikyu_vec){haikyu_ratio(vector.x, length), haikyu_ratio(vector.y, length)} :
                    (struct haikyu_vec){0, 0};
}

static void spike(struct haikyu_match *match, struct haikyu_entity_state *ball, const struct haikyu_entity *player)
{
    const struct haikyu_entity_state *state = &player->state;
    struct haikyu_vec to_ball = normalize((struct haikyu_vec){
        ball->position.x - state->position.x, ball->position.y - state->position.y,
    });
    struct haikyu_vec downward = normalize((struct haikyu_vec){state->facing * HAIKYU_NUMBER_ONE, HAIKYU_FIXED(-3, 5)});
    struct haikyu_vec direction = normalize(haikyu_vec_add(haikyu_vec_scale(to_ball, HAIKYU_FIXED(3, 10)),
                                                            haikyu_vec_scale(downward, HAIKYU_FIXED(7, 10))));
    ball->velocity = haikyu_vec_scale(direction, 14 * match->characters[player->definition->side]->power);
}

static void ball_event(struct haikyu_game *game, const struct haikyu_ball_event *event)
{
    struct haikyu_match *match = game->rules_data;
    struct haikyu_entity_state *ball = &event->ball->state;
    if (event->type == HAIKYU_BALL_ACTION_RANGE && event->other->state.action == HAIKYU_ACTION_SPIKE)
        spike(match, ball, event->other);
    haikyu_number speed = haikyu_vec_length(ball->velocity);
    sound(match, speed > HAIKYU_PX(12) ? HAIKYU_SFX_HARD : HAIKYU_SFX_SOFT);
    if (event->type != HAIKYU_BALL_FLOOR || haikyu_window_debug.no_score)
        return;
    if (match->phase == HAIKYU_RALLY || match->phase == HAIKYU_SERVE_TOSS) {
        enum haikyu_player loser = match->phase == HAIKYU_RALLY ? event->court_side : match->server;
        match->last_scorer = other_side(loser);
        ++match->score[match->last_scorer];
        match->phase = HAIKYU_POINT;
        ball->velocity = (struct haikyu_vec){0, 0};
        if (speed > HAIKYU_PX(14))
            sound(match, HAIKYU_SFX_CROWD);
    }
}

static void after_tick(struct haikyu_game *game)
{
    struct haikyu_match *match = game->rules_data;
    struct haikyu_entity_state *ball = &match->entities[HAIKYU_BALL_ENTITY].state;
    switch (match->phase) {
    case HAIKYU_SERVE_READY:
        attach_ball(match);
        break;
    case HAIKYU_SERVE_TOSS:
        ball->velocity.y -= TOSS_EXTRA_GRAVITY;
        break;
    case HAIKYU_RALLY:
        if (match->cheer_cooldown)
            --match->cheer_cooldown;
        else if (haikyu_vec_length(ball->velocity) > HAIKYU_PX(20)) {
            match->cheer_cooldown = CHEER_COOLDOWN;
            sound(match, HAIKYU_SFX_CROWD);
        }
        break;
    case HAIKYU_POINT: {
        enum haikyu_player scorer = match->last_scorer;
        if (match->score[scorer] == HAIKYU_POINTS_TO_WIN) {
            if (++match->sets[scorer] == HAIKYU_SETS_TO_WIN) {
                match->phase = HAIKYU_GAME_OVER;
                sound(match, HAIKYU_SFX_WIN);
                sound(match, HAIKYU_SFX_CROWD);
                break;
            }
            match->score[HAIKYU_PLAYER_LEFT] = match->score[HAIKYU_PLAYER_RIGHT] = 0;
            sound(match, HAIKYU_SFX_SET);
            sound(match, HAIKYU_SFX_CROWD);
        } else {
            sound(match, HAIKYU_SFX_SCORE);
        }
        begin_rally(match, scorer);
        break;
    }
    case HAIKYU_GAME_OVER:
        break;
    }
}

void haikyu_match_init(struct haikyu_match *match, enum haikyu_character_id left,
                       enum haikyu_character_id right, enum haikyu_player first_server,
                       void (*play_sound)(struct haikyu_game *, const char *), void *sound_data)
{
    *match = (struct haikyu_match){
        .game = {
            .scene = {.entities = match->entities, .capacity = HAIKYU_MATCH_ENTITY_COUNT},
            .court = {HAIKYU_PX(HAIKYU_VIEW_WIDTH), HAIKYU_PX(HAIKYU_VIEW_HEIGHT)},
            .handlers = {.resolve_action = resolve_action, .ball_event = ball_event, .after_tick = after_tick, .play_sound = play_sound},
            .rules_data = match,
        },
        .characters = {&haikyu_characters[left], &haikyu_characters[right]},
        .sound_data = sound_data,
    };
    for (enum haikyu_player side = HAIKYU_PLAYER_LEFT; side < HAIKYU_PLAYER_COUNT; ++side) {
        const struct haikyu_character *character = match->characters[side];
        struct haikyu_entity_def *definition = &match->player_defs[side];
        haikyu_number size = HAIKYU_PLAYER_SIZE * character->physique;
        *definition = (struct haikyu_entity_def){
            .role = HAIKYU_ROLE_PLAYER, .layer = HAIKYU_LAYER_ENTITY, .side = side, .asset_id = character->id,
            .size = {size, size}, .gravity = PLAYER_GRAVITY, .apex_threshold = HAIKYU_PX(2),
            .arm_length = HAIKYU_ARM_LENGTH * character->physique, .data = character,
        };
        for (enum haikyu_action type = HAIKYU_ACTION_IDLE; type < HAIKYU_ACTION_COUNT; ++type)
            if (player_actions[type].hitboxes)
                definition->actions[type] = &player_actions[type];
        match->players[side].stamina = character->stamina;
    }
    for (unsigned i = 0; i < HAIKYU_MATCH_ENTITY_COUNT; ++i) {
        const struct haikyu_entity_def *definition = &scene_definitions[i];
        if (i == HAIKYU_LEFT_ENTITY || i == HAIKYU_RIGHT_ENTITY)
            definition = &match->player_defs[i == HAIKYU_LEFT_ENTITY ? HAIKYU_PLAYER_LEFT : HAIKYU_PLAYER_RIGHT];
        haikyu_scene_register(&match->game.scene, (struct haikyu_entity){
            .id = i, .definition = definition, .state = {.position = {HAIKYU_PX(HAIKYU_VIEW_WIDTH / 2), 0}, .facing = 1},
        });
    }
    begin_rally(match, first_server);
}

void haikyu_match_tick(struct haikyu_match *match, const struct haikyu_inputs *inputs)
{
    if (match->phase != HAIKYU_GAME_OVER)
        haikyu_game_tick(&match->game, inputs);
}
