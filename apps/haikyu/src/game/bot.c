#include "bot.h"

enum { PREDICTION_TICKS = 150, RECEIVE_HOLD = 8, RECEIVE_INTERVAL = 11,
       JUMP_INTERVAL = 18, SPIKE_INTERVAL = 58, DIVE_INTERVAL = 78,
       UNDERHAND_TARGET_HEIGHT = 52 };

struct profile {
    haikyu_number home_ratio, attack_extra, receive_extra;
    bool jump_serve;
};

static const struct profile profiles[] = {
    [HAIKYU_BOT_ATTACK] = {HAIKYU_FIXED(62, 100), HAIKYU_PX(48), 0, true},
    [HAIKYU_BOT_DEFENSE] = {HAIKYU_FIXED(72, 100), HAIKYU_PX(-16), HAIKYU_PX(28), false},
    [HAIKYU_BOT_RALLY] = {HAIKYU_FIXED(67, 100), HAIKYU_PX(12), HAIKYU_PX(16), true},
};

struct prediction {
    haikyu_number x;
    unsigned tick;
    bool own_court;
};

static haikyu_number distance(haikyu_number a, haikyu_number b)
{
    return a < b ? b - a : a - b;
}

/* 낙하지점과 리시브 높이에서 만날 첫 위치를 공의 중력과 벽 반사로 예측한다. */
static struct prediction predict(const struct haikyu_match *match, haikyu_number receive_height)
{
    const struct haikyu_entity *ball = &match->entities[HAIKYU_BALL_ENTITY];
    haikyu_number net = match->entities[HAIKYU_NET_ENTITY].state.position.x;
    haikyu_number left = HAIKYU_PX(HAIKYU_BALL_RADIUS), right = match->game.court.width - left;
    haikyu_number top = match->game.court.height - left;
    struct haikyu_vec p = ball->state.position, v = ball->state.velocity;
    struct prediction first = {.x = p.x, .tick = PREDICTION_TICKS};
    for (unsigned tick = 0; tick <= PREDICTION_TICKS; ++tick) {
        if (p.x >= net) {
            if (!first.own_court)
                first = (struct prediction){.x = p.x, .tick = tick, .own_court = true};
            if (p.y <= receive_height)
                return (struct prediction){.x = p.x, .tick = tick, .own_court = true};
        }
        if (tick && p.y <= left) {
            if (!first.own_court)
                first = (struct prediction){.x = p.x, .tick = tick};
            break;
        }
        v.y -= ball->definition->gravity;
        p = haikyu_vec_add(p, v);
        if (p.x < left || p.x > right) {
            p.x = p.x < left ? left : right;
            v.x = haikyu_multiply(-v.x, ball->definition->restitution);
        }
        if (p.y > top) {
            p.y = top;
            v.y = haikyu_multiply(-v.y, ball->definition->restitution);
        }
    }
    return first;
}

static haikyu_number clamp_target(const struct haikyu_match *match, const struct haikyu_entity *player,
                                  haikyu_number target)
{
    const struct haikyu_entity *net = &match->entities[HAIKYU_NET_ENTITY];
    haikyu_number half = player->definition->size.x / 2;
    haikyu_number minimum = net->state.position.x + net->definition->size.x / 2 + half;
    haikyu_number maximum = match->game.court.width - half;
    return target < minimum ? minimum : target > maximum ? maximum : target;
}

static unsigned move_toward(haikyu_number x, haikyu_number target)
{
    if (distance(x, target) <= HAIKYU_PX(12))
        return 0;
    return HAIKYU_BUTTON_BIT(x > target ? HAIKYU_BUTTON_LEFT : HAIKYU_BUTTON_RIGHT);
}

static unsigned serve(struct haikyu_bot *bot, const struct haikyu_match *match, const struct profile *profile,
                       const struct haikyu_entity *player, const struct haikyu_entity_state *ball, bool low_stamina)
{
    if (match->phase == HAIKYU_SERVE_READY) {
        if (bot->tick < 2)
            return 0;
        bot->toss_tick = bot->tick;
        return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_ACTION);
    }
    if (bot->serve_hit || ball->velocity.y > 0)
        return 0;
    unsigned elapsed = bot->tick - bot->toss_tick;
    unsigned types = match->characters[HAIKYU_PLAYER_RIGHT]->serves;
    bool prefer_jump = (types & HAIKYU_JUMP_SERVE) && profile->jump_serve && !low_stamina;
    haikyu_number head = player->state.position.y + player->definition->size.y;
    if (prefer_jump && !bot->serve_jumped && player->state.on_ground && elapsed >= 44 &&
        ball->position.y >= head + player->definition->arm_length / 3) {
        bot->serve_jumped = true;
        return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_UP);
    }
    enum haikyu_serve_type type;
    if (elapsed < 28 || !haikyu_match_serve_window(match, HAIKYU_PLAYER_RIGHT, &type))
        return 0;
    if (prefer_jump && type != HAIKYU_JUMP_SERVE && elapsed < 82)
        return 0;
    /* 언더핸드는 공이 낮을수록 각도가 낮아져 네트까지 더 멀리 날아간다. */
    if (type == HAIKYU_UNDERHAND && ball->position.y > HAIKYU_PX(UNDERHAND_TARGET_HEIGHT))
        return 0;
    bot->serve_hit = true;
    return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_ACTION);
}

unsigned haikyu_bot_buttons(struct haikyu_bot *bot, const struct haikyu_match *match)
{
    if (bot->rally != match->rally_number)
        *bot = (struct haikyu_bot){.rally = match->rally_number};
    ++bot->tick;
    const struct haikyu_entity *player = &match->entities[HAIKYU_RIGHT_ENTITY];
    const struct haikyu_entity_state *state = &player->state, *ball = &match->entities[HAIKYU_BALL_ENTITY].state;
    const struct haikyu_character *character = match->characters[HAIKYU_PLAYER_RIGHT];
    const struct profile *profile = &profiles[character->bot];
    haikyu_number stamina = haikyu_ratio(match->players[HAIKYU_PLAYER_RIGHT].stamina, character->stamina);
    bool low_stamina = stamina <= HAIKYU_FIXED(35, 100);
    bool serving = match->phase == HAIKYU_SERVE_READY || match->phase == HAIKYU_SERVE_TOSS;
    if (serving && match->server == HAIKYU_PLAYER_RIGHT)
        return serve(bot, match, profile, player, ball, low_stamina);

    haikyu_number net = match->entities[HAIKYU_NET_ENTITY].state.position.x;
    haikyu_number x = state->position.x, ball_x = ball->position.x, ball_y = ball->position.y;
    bool own_side = ball_x >= net, threat = serving && match->server == HAIKYU_PLAYER_LEFT;
    haikyu_number receive_height = HAIKYU_PX(threat ? 168 : 145);
    struct prediction trajectory = predict(match, receive_height);
    if (!own_side && !trajectory.own_court) {
        bot->consecutive_receives = 0;
        return move_toward(x, clamp_target(match, player, haikyu_multiply(match->game.court.width, profile->home_ratio)));
    }

    haikyu_number target = clamp_target(match, player, trajectory.x);
    haikyu_number from_ball = distance(x, ball_x);
    bool fast = haikyu_vec_length(ball->velocity) >= HAIKYU_PX(12);
    bool suppress = low_stamina && bot->consecutive_receives >= 2 && ball_y > HAIKYU_PX(82);
    bool can_receive = own_side && state->on_ground && !suppress &&
                       from_ball <= HAIKYU_PX(threat ? 116 : 88) + profile->receive_extra &&
                       ball_y <= (fast ? HAIKYU_PX(220) : receive_height) &&
                       (fast || ball->velocity.y <= HAIKYU_FIXED(24, 10));
    if (can_receive && state->action == HAIKYU_ACTION_RECEIVE_READY && bot->tick <= bot->receive_until)
        return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOWN);

    if (own_side && !state->on_ground && !low_stamina && !threat && bot->tick >= bot->next_attack &&
        from_ball <= HAIKYU_PX(58) && ball_y >= HAIKYU_PX(162) &&
        distance(ball_y, state->position.y + player->definition->size.y) <= HAIKYU_PX(72)) {
        if (state->facing > 0)
            return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_LEFT);
        bot->next_attack = bot->tick + SPIKE_INTERVAL;
        bot->consecutive_receives = 0;
        return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_ACTION);
    }
    if (can_receive && bot->tick >= bot->next_receive) {
        bot->receive_until = bot->tick + RECEIVE_HOLD;
        bot->next_receive = bot->tick + RECEIVE_INTERVAL;
        ++bot->consecutive_receives;
        return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOWN);
    }

    haikyu_number speed = haikyu_multiply(character->speed, stamina < HAIKYU_FIXED(45, 100) ? HAIKYU_FIXED(45, 100) : stamina);
    haikyu_number from_target = distance(x, target);
    if (own_side && state->on_ground && bot->tick >= bot->next_dive && stamina > HAIKYU_FIXED(18, 100) &&
        ball_y <= HAIKYU_PX(threat ? 62 : 76) && from_target >= HAIKYU_PX(70) && from_target <= HAIKYU_PX(260) &&
        from_target > speed * (int)trajectory.tick + HAIKYU_PX(8)) {
        bot->next_dive = bot->tick + DIVE_INTERVAL;
        return HAIKYU_BUTTON_BIT(ball_x < x ? HAIKYU_BUTTON_DOUBLE_LEFT : HAIKYU_BUTTON_DOUBLE_RIGHT);
    }
    if (!threat && own_side && !low_stamina && ball_y >= HAIKYU_PX(162) + profile->attack_extra &&
        ball_y <= HAIKYU_PX(382)) {
        if (state->on_ground && bot->tick >= bot->next_jump && from_ball <= HAIKYU_PX(72) &&
            ball_y <= HAIKYU_PX(318)) {
            bot->next_jump = bot->tick + JUMP_INTERVAL;
            return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_UP);
        }
        target = clamp_target(match, player, ball_x + HAIKYU_PX(22));
    }
    return move_toward(x, target);
}
