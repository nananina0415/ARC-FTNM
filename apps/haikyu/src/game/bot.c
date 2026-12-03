#include "bot.h"

enum { PREDICTION_TICKS = 150, RECEIVE_INTERVAL = 11, JUMP_INTERVAL = 18,
       SPIKE_INTERVAL = 58, DIVE_INTERVAL = 78, RECEIVE_FOLLOW_TICKS = 72,
       JUMP_SERVE_WAIT = 44, JUMP_SERVE_MIN_AIR = 12, JUMP_SERVE_FALLBACK = 82 };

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
    haikyu_number target;
    unsigned landing_tick, intercept_tick;
};

static haikyu_number distance(haikyu_number a, haikyu_number b)
{
    return a < b ? b - a : a - b;
}

static haikyu_number clamp_target(const struct haikyu_match *match, haikyu_number target)
{
    haikyu_number margin = HAIKYU_PX(HAIKYU_PLAYER_SIZE / 2 + 9);
    haikyu_number minimum = match->entities[HAIKYU_NET_ENTITY].state.position.x + margin;
    haikyu_number maximum = match->game.court.width - margin;
    return target < minimum ? minimum : target > maximum ? maximum : target;
}

/* 수비 목표는 코트 안 리시브 지점, 코트 진입 지점, 예상 낙하지점 순으로 정한다. */
static struct prediction predict(const struct haikyu_match *match)
{
    const struct haikyu_entity *ball = &match->entities[HAIKYU_BALL_ENTITY];
    haikyu_number net = match->entities[HAIKYU_NET_ENTITY].state.position.x;
    haikyu_number left = HAIKYU_PX(HAIKYU_BALL_RADIUS), right = match->game.court.width - left;
    struct haikyu_vec p = ball->state.position, v = ball->state.velocity;
    struct prediction result = {.landing_tick = PREDICTION_TICKS + 1, .intercept_tick = PREDICTION_TICKS + 1};
    haikyu_number first_own = 0, intercept = 0, landing = p.x;
    unsigned tick = 0;
    for (;;) {
        if (p.x >= net) {
            if (!first_own)
                first_own = p.x;
            if (!intercept && p.y <= HAIKYU_PX(145)) {
                intercept = p.x;
                result.intercept_tick = tick;
            }
        }
        if (tick && p.y <= HAIKYU_PX(16) && result.landing_tick > PREDICTION_TICKS) {
            landing = p.x;
            result.landing_tick = tick;
        }
        if (tick == PREDICTION_TICKS)
            break;
        struct haikyu_vec next = haikyu_vec_add(p, v);
        if (tick && next.y <= 0)
            break;
        p = next;
        v.y -= ball->definition->gravity;
        if (p.x < left || p.x > right) {
            p.x = p.x < left ? left : right;
            v.x = haikyu_multiply(-v.x, ball->definition->restitution);
        }
        ++tick;
    }
    if (result.landing_tick > PREDICTION_TICKS) {
        result.landing_tick = tick;
        landing = p.x;
    }
    result.target = clamp_target(match, intercept ? intercept : first_own ? first_own : landing);
    return result;
}

static unsigned move_toward(haikyu_number x, haikyu_number target)
{
    if (distance(x, target) <= HAIKYU_PX(12))
        return 0;
    return HAIKYU_BUTTON_BIT(x > target ? HAIKYU_BUTTON_LEFT : HAIKYU_BUTTON_RIGHT);
}

static unsigned serve(struct haikyu_bot *bot, const struct haikyu_match *match, const struct profile *profile,
                      const struct haikyu_entity_state *player, const struct haikyu_entity_state *ball, bool low_stamina)
{
    if (match->phase == HAIKYU_SERVE_READY) {
        bot->serve_hit = false;
        bot->attack_plan = false;
        if (bot->tick < 2)
            return 0;
        bot->toss_tick = bot->tick;
        return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_ACTION);
    }
    if (bot->serve_hit || ball->velocity.y > 0)
        return 0;

    unsigned types = match->characters[HAIKYU_PLAYER_RIGHT]->serves;
    bool jump = (types & HAIKYU_JUMP_SERVE) && ((profile->jump_serve && !low_stamina) ||
                                              !(types & (HAIKYU_UNDERHAND | HAIKYU_OVERHAND)));
    haikyu_number head = player->position.y + HAIKYU_PX(HAIKYU_PLAYER_SIZE);
    haikyu_number arm = HAIKYU_PX(HAIKYU_ARM_LENGTH), height = ball->position.y;
    unsigned elapsed = bot->tick - bot->toss_tick;
    haikyu_number dx = player->position.x - ball->position.x;
    bool within_front = dx > 0 && dx <= arm + HAIKYU_PX(8);
    bool hit;
    if (jump) {
        if (player->on_ground && elapsed >= JUMP_SERVE_WAIT && height >= head + arm * 35 / 100 &&
            bot->tick >= bot->next_jump) {
            bot->jump_tick = bot->tick;
            bot->next_jump = bot->tick + JUMP_INTERVAL;
            return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_UP);
        }
        hit = within_front &&
              ((!player->on_ground && bot->tick - bot->jump_tick >= JUMP_SERVE_MIN_AIR &&
                elapsed >= JUMP_SERVE_WAIT + JUMP_SERVE_MIN_AIR && height >= head - arm * 15 / 100 &&
                height <= head + arm * 105 / 100) ||
               (elapsed >= JUMP_SERVE_FALLBACK && player->on_ground && height >= player->position.y && height <= head + arm));
    } else if (types & HAIKYU_UNDERHAND) {
        haikyu_number max_height = HAIKYU_PX(elapsed >= 76 ? 78 : 64);
        hit = elapsed >= 28 && within_front && height >= player->position.y && height <= max_height;
    } else {
        hit = elapsed >= 28 && within_front && height >= head && height <= head + arm;
    }
    if (!hit)
        return 0;
    bot->serve_hit = true;
    bot->next_attack = bot->tick + SPIKE_INTERVAL;
    return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_ACTION);
}

static unsigned receive(struct haikyu_bot *bot)
{
    bot->attack_plan = false;
    bot->next_receive = bot->tick + RECEIVE_INTERVAL;
    bot->follow_receive_until = bot->tick + RECEIVE_FOLLOW_TICKS;
    ++bot->consecutive_receives;
    return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_DOWN);
}

unsigned haikyu_bot_buttons(struct haikyu_bot *bot, const struct haikyu_match *match)
{
    ++bot->tick;
    const struct haikyu_entity_state *player = &match->entities[HAIKYU_RIGHT_ENTITY].state;
    const struct haikyu_entity_state *opponent = &match->entities[HAIKYU_LEFT_ENTITY].state;
    const struct haikyu_entity_state *ball = &match->entities[HAIKYU_BALL_ENTITY].state;
    const struct haikyu_character *character = match->characters[HAIKYU_PLAYER_RIGHT];
    const struct profile *profile = &profiles[character->bot];
    haikyu_number stamina = haikyu_ratio(match->players[HAIKYU_PLAYER_RIGHT].stamina, character->stamina);
    bool low_stamina = stamina <= HAIKYU_FIXED(35, 100);
    bool serving = match->phase == HAIKYU_SERVE_READY || match->phase == HAIKYU_SERVE_TOSS;
    if (serving && match->server == HAIKYU_PLAYER_RIGHT)
        return serve(bot, match, profile, player, ball, low_stamina);

    haikyu_number net = match->entities[HAIKYU_NET_ENTITY].state.position.x;
    haikyu_number x = player->position.x, ball_x = ball->position.x, ball_y = ball->position.y;
    bool own_side = ball_x >= net;
    if (!own_side && ball->velocity.x <= 0) {
        bot->consecutive_receives = 0;
        bot->attack_plan = false;
        haikyu_number home = net + haikyu_multiply(match->game.court.width / 2, profile->home_ratio);
        return move_toward(x, clamp_target(match, home));
    }

    struct prediction trajectory = predict(match);
    haikyu_number target = trajectory.target, from_target = distance(x, target), from_ball = distance(x, ball_x);
    bool threat = match->server == HAIKYU_PLAYER_LEFT &&
                  (serving || !own_side || opponent->action == HAIKYU_ACTION_SERVE ||
                   opponent->action == HAIKYU_ACTION_SERVE_HIT || opponent->action == HAIKYU_ACTION_JUMP);
    haikyu_number ball_speed = haikyu_vec_length(ball->velocity);
    bool fast = ball_speed >= HAIKYU_PX(12);
    haikyu_number receive_range = HAIKYU_PX(threat ? 116 : 88) + profile->receive_extra;
    bool near = from_ball <= receive_range ||
                (from_target <= HAIKYU_FIXED(216, 10) && from_ball <= receive_range + HAIKYU_PX(26));
    bool suppress = low_stamina && bot->consecutive_receives >= 2 && ball_y > HAIKYU_PX(82);
    bool can_receive = own_side && player->on_ground && bot->tick >= bot->next_receive && near && !suppress &&
                       ball_y <= HAIKYU_PX(fast ? 220 : threat ? 168 : 145) &&
                       (ball->velocity.y <= HAIKYU_FIXED(24, 10) || ball_speed > HAIKYU_PX(8));
    if (can_receive && (threat || fast))
        return receive(bot);

    bool follow = bot->tick <= bot->follow_receive_until;
    bool airborne_attack = player->action == HAIKYU_ACTION_JUMP || player->action == HAIKYU_ACTION_BLOCK;
    if (!threat && own_side && !player->on_ground && !low_stamina && bot->tick >= bot->next_attack &&
        (bot->attack_plan || airborne_attack || follow) && player->facing < 0 && from_ball <= HAIKYU_PX(58) &&
        ball_y >= HAIKYU_PX(162) && distance(ball_y, player->position.y + HAIKYU_PX(HAIKYU_PLAYER_SIZE)) <= HAIKYU_PX(72)) {
        bot->next_attack = bot->tick + SPIKE_INTERVAL;
        bot->attack_plan = true;
        return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_ACTION);
    }
    if (can_receive)
        return receive(bot);

    unsigned ticks = trajectory.intercept_tick < trajectory.landing_tick ? trajectory.intercept_tick : trajectory.landing_tick;
    if (!ticks)
        ticks = 1;
    haikyu_number walking_ratio = stamina ? (stamina < HAIKYU_FIXED(45, 100) ? HAIKYU_FIXED(45, 100) : stamina) :
                                           HAIKYU_NUMBER_ONE;
    haikyu_number speed = 5 * walking_ratio;
    if (own_side && player->on_ground && bot->tick >= bot->next_dive && stamina > HAIKYU_FIXED(18, 100) &&
        ball_y <= HAIKYU_PX(threat ? 62 : 76) && (!low_stamina || ball_y <= HAIKYU_FIXED(5084, 100)) &&
        (from_target >= HAIKYU_PX(70) || from_ball >= HAIKYU_PX(70)) && from_target <= HAIKYU_PX(260) &&
        from_target > speed * (int)ticks + HAIKYU_PX(8)) {
        bot->next_dive = bot->tick + DIVE_INTERVAL;
        bot->attack_plan = false;
        return HAIKYU_BUTTON_BIT(ball_x < x ? HAIKYU_BUTTON_DOUBLE_LEFT : HAIKYU_BUTTON_DOUBLE_RIGHT);
    }
    bool prepare_attack = low_stamina ? follow && ball_y >= HAIKYU_PX(194) :
        (ball_y >= HAIKYU_PX(162) + profile->attack_extra && ball_y <= HAIKYU_PX(382)) ||
        (follow && ball_y >= HAIKYU_PX(128));
    if (!threat && own_side && prepare_attack) {
        bot->attack_plan = true;
        if (player->on_ground && !low_stamina && bot->tick >= bot->next_jump &&
            from_ball <= HAIKYU_FIXED(725, 10) && ball_y >= HAIKYU_PX(162) && ball_y <= HAIKYU_PX(318)) {
            bot->next_jump = bot->tick + JUMP_INTERVAL;
            return HAIKYU_BUTTON_BIT(HAIKYU_BUTTON_UP);
        }
        target = clamp_target(match, ball_x - HAIKYU_PX(22));
    } else if (!threat && low_stamina && suppress) {
        bot->attack_plan = true;
        target = clamp_target(match, (x - HAIKYU_PX(48) + target) / 2);
    } else {
        bot->attack_plan = false;
    }
    return move_toward(x, target);
}
