#ifndef HAIKYU_BOT_H
#define HAIKYU_BOT_H

#include "match.h"

struct haikyu_bot {
    unsigned rally, tick, toss_tick;
    unsigned next_attack, next_jump, next_receive, next_dive, receive_until;
    unsigned consecutive_receives;
    bool serve_jumped, serve_hit;
};

unsigned haikyu_bot_buttons(struct haikyu_bot *bot, const struct haikyu_match *match);

#endif
