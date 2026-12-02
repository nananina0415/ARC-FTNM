/*
 * Score file structure
 *
 * @(#)score.h	4.6 (Berkeley) 02/05/99
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#ifndef ROGUE_SCORE_H
#define ROGUE_SCORE_H

struct sc_ent {
    unsigned int sc_uid;
    int sc_score;
    unsigned int sc_flags;
    unsigned short sc_monster;
    char sc_name[MAXSTR];
    int sc_level;
    unsigned int sc_time;
    uint64_t sc_turns;
    bool sc_has_turns;
};

typedef struct sc_ent SCORE;

enum { SCORE_DISPLAY_LIMIT = 16 };

static inline bool score_entry_present(const SCORE *entry)
{
    return entry->sc_name[0] != '\0' || entry->sc_score > 0;
}

void	rd_score(SCORE *top_ten);
void	wr_score(SCORE *top_ten);
void format_score_time(const SCORE *entry, char *text, size_t size);
const char *score_outcome(unsigned int reason);
const char *score_death_cause(const SCORE *entry, bool article);

#endif
