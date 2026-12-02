/*
 * File for the fun ends
 * Death or a total win
 *
 * @(#)rip.c	4.57 (Berkeley) 02/05/99
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <signal.h>
#include <ctype.h>
#include <curses.h>
#include "core/rogue.h"
#include "platform/pixel_display.h"
#include "game/ui/front_screen.h"
#include "game/ui/glyph_bitmap.h"

enum { GRAVE_TOP = 4, GRAVE_OFFSET = NUMCOLS / 2 - 28,
       GRAVE_TEXT_LEFT = GRAVE_OFFSET + 19, GRAVE_TEXT_RIGHT = GRAVE_OFFSET + 37 };

static const char *const rip[] = {
    "                       __________",
    "                      /          \\",
    "                     /    REST    \\",
    "                    /      IN      \\",
    "                   /     PEACE      \\",
    "                  /                  \\",
    "                  |                  |",
    "                  |                  |",
    "                  |                  |",
    "                  |                  |",
    "                  |                  |",
    "                 *|     *  *  *      | *",
    "         ________)/\\\\_//(\\/(/\\)/\\//\\/|_)_______",
};

static void grave_line(int row, const char *text)
{
    int width = (int)text_width(text);
    int column = GRAVE_TEXT_LEFT + max(0, GRAVE_TEXT_RIGHT - GRAVE_TEXT_LEFT - width) / 2;
    write_result_text_at(GRAVE_TOP + row, column, GRAVE_TEXT_RIGHT, text);
}

static void grave_name(void)
{
    const char *tail = whoami;
    int columns = 0;
    while (*tail) {
        const char *next = tail;
        int width = text_glyph_columns(decode_utf8(&next));
        if (columns + width > GRAVE_TEXT_RIGHT - GRAVE_TEXT_LEFT)
            break;
        columns += width;
        tail = next;
    }
    if (*tail) {
        char first[MAXSTR];
        size_t bytes = (size_t)(tail - whoami);
        memcpy(first, whoami, bytes);
        first[bytes] = '\0';
        grave_line(5, first);
    } else {
        tail = whoami;
    }
    grave_line(6, tail);
}

const char *score_outcome(unsigned int reason)
{
    static const RogueText outcomes[] = {
        TXT_SCORE_DIED, TXT_SCORE_QUIT, TXT_SCORE_WON, TXT_SCORE_DIED_WITH_AMULET
    };
    return reason < sizeof outcomes / sizeof *outcomes ?
           lang_text(outcomes[reason]) : lang_text(TXT_DEATH_UNKNOWN);
}

const char *score_death_cause(const SCORE *entry, bool article)
{
    if (entry->sc_flags == 0 || entry->sc_flags == 3)
        return killname((char)entry->sc_monster, article);
    return NULL;
}

void format_score_time(const SCORE *entry, char *text, size_t size)
{
    if (entry->sc_has_turns)
        format_adventure_time(text, size, entry->sc_turns, FALSE);
    else
        snprintf(text, size, "%s", lang_text(TXT_SCORE_TIME_UNKNOWN));
}

static int insert_score(SCORE *scores, int amount, int flags, char monster)
{
    unsigned int uid = md_getuid();
    int rank = 0;
    for (; rank < (int)numscores; ++rank) {
        if (!score_entry_present(&scores[rank]) || amount > scores[rank].sc_score)
            break;
        if (!allscore && flags != 2 && scores[rank].sc_uid == uid && scores[rank].sc_flags != 2)
            return -1;
    }
    if (rank == (int)numscores)
        return -1;

    int replace = rank;
    for (; replace < (int)numscores - 1; ++replace)
        if (!allscore && flags != 2 && scores[replace].sc_uid == uid && scores[replace].sc_flags != 2)
            break;
    memmove(scores + rank + 1, scores + rank, (size_t)(replace - rank) * sizeof *scores);
    SCORE *entry = scores + rank;
    *entry = (SCORE){
        .sc_uid = uid, .sc_score = amount, .sc_flags = (unsigned int)flags,
        .sc_monster = (unsigned char)monster, .sc_level = max(max_level, level),
        .sc_time = (unsigned int)time(NULL),
        .sc_turns = adventure_turns, .sc_has_turns = TRUE
    };
    snprintf(entry->sc_name, sizeof entry->sc_name, "%s", whoami);
    return rank;
}

static void print_score_entry(const SCORE *entry, int rank)
{
    printf(lang_text(TXT_SCORE_STDOUT_ENTRY), rank, entry->sc_score, entry->sc_name,
           score_outcome(entry->sc_flags), entry->sc_level);
    const char *cause = score_death_cause(entry, TRUE);
    if (cause)
        printf(lang_text(TXT_SCORE_STDOUT_CAUSE), cause);
    char elapsed[MAXSTR];
    format_score_time(entry, elapsed, sizeof elapsed);
    printf("  %s", elapsed);
}

#ifdef MASTER
static bool manage_scores(bool edit)
{
    SCORE *scores = calloc(numscores, sizeof *scores);
    if (!scores)
        return FALSE;

    pixel_hide();
    endwin();
    resetltchars();

    bool locked = edit && scoreboard && lock_sc();
    rd_score(scores);
    bool changed = FALSE;
    puts(lang_text(TXT_FRONT_SCORES));
    for (unsigned int i = 0; i < numscores && score_entry_present(&scores[i]);) {
        print_score_entry(&scores[i], (int)i + 1);
        if (!edit) {
            printf(" (%s)", md_getrealname(scores[i].sc_uid));
        } else if (locked) {
            char answer[16];
            printf(" %s", lang_text(TXT_SCORE_WIZARD_DELETE));
            fflush(stdout);
            if (fgets(answer, sizeof answer, stdin) && answer[0] == 'd') {
                memmove(scores + i, scores + i + 1, (numscores - i - 1) * sizeof *scores);
                scores[numscores - 1] = (SCORE){0};
                changed = TRUE;
                continue;
            }
        }
        putchar('\n');
        ++i;
    }
    if (locked) {
        if (changed)
            wr_score(scores);
        unlock_sc();
    }
    free(scores);
    pixel_show();
    return TRUE;
}
#endif

void score(int amount, int flags, char monster)
{
    start_score();
    if (flags >= 0) {
        write_result_text(STATLINE, lang_text(TXT_END_CONTINUE_ENTER));
        refresh_game_window(game_screen);
#ifdef MASTER
        if (wizard) {
            char mode[MAXSTR] = {0};
            get_str(mode, game_screen);
            bool edit = strcmp(mode, "edit") == 0;
            if ((edit || strcmp(mode, "names") == 0) && manage_scores(edit))
                return;
        } else
#endif
            wait_for('\n');
    }
    SCORE *scores = calloc(numscores, sizeof *scores);
    int rank = -1;
    if (scores) {
        bool eligible = flags >= 0 && (amount > 0 || (amount == 0 && flags != 1));
        bool locked = eligible && !noscore && scoreboard && lock_sc();
        rd_score(scores);
        if (locked) {
            rank = insert_score(scores, amount, flags, monster);
            if (rank >= 0)
                wr_score(scores);
            unlock_sc();
        }
    }

    if (flags >= 0) {
        front_set_score_result(scores, rank);
        return;
    }
    puts(lang_text(TXT_FRONT_SCORES));
    puts(lang_text(TXT_FRONT_SCORE_COLUMNS));
    for (unsigned int i = 0; scores && i < numscores && score_entry_present(&scores[i]); ++i) {
        print_score_entry(&scores[i], (int)i + 1);
        putchar('\n');
    }
    free(scores);
}

/*
 * death:
 *	Do something really fun when he dies
 */

void
death(char monst)
{
    finish_player_action();
    bool removed = complete_save_slot();
    signal(SIGINT, leave);
    purse -= purse / 10;
    set_dungeon_visible(FALSE);
    wclear(game_screen);
    clear_game_text();

    if (!removed)
        write_result_text(1, lang_text(TXT_SLOT_DELETE_ERROR));
    write_result_text(2, lang_text(TXT_END_DEATH_TITLE));
    char text[MAXSTR];
    if (tombstone) {
        for (size_t i = 0; i < sizeof rip / sizeof *rip; ++i)
            mvwaddstr(game_screen, GRAVE_TOP + (int)i, GRAVE_OFFSET, rip[i]);
        grave_name();
        snprintf(text, sizeof text, "%d Au", purse);
        grave_line(7, text);
        grave_line(8, lang_text(TXT_END_GRAVE_CAUSE));
        grave_line(9, killname(monst, TRUE));
        time_t now = time(NULL);
        struct tm *date = localtime(&now);
        if (date && date->tm_year > 70) {
            snprintf(text, sizeof text, "%d", date->tm_year + 1900);
            grave_line(10, text);
        }
    } else {
        snprintf(text, sizeof text, lang_text(TXT_END_DEATH_CAUSE), killname(monst, TRUE));
        write_result_text(18, text);
    }

    snprintf(text, sizeof text, lang_text(TXT_END_DEATH_DETAILS), level, purse);
    write_result_text(20, text);
    score(purse, amulet ? 3 : 0, monst);
    finish_game();
}

/*
 * total_winner:
 *	Code for a winner
 */

void
total_winner()
{
    THING *obj;
    struct obj_info *op;
    int worth = 0;
    int oldpurse;

    bool removed = complete_save_slot();
    set_dungeon_visible(FALSE);
    wclear(game_screen);
    if (!removed)
        write_result_text(1, lang_text(TXT_SLOT_DELETE_ERROR));
    write_result_text(6, lang_text(TXT_END_VICTORY_TITLE));
    write_result_text(8, lang_text(TXT_END_VICTORY_LOOT));
    write_result_text(STATLINE, lang_text(TXT_HINT_CONTINUE_SPACE));
    refresh_game_window(game_screen);
    wait_for(' ');
    wclear(game_screen);
    clear_game_text();
    write_result_text(0, lang_text(TXT_END_VALUE_ITEM));
    int row = 1;
    oldpurse = purse;
    for (obj = pack; obj != NULL; obj = next(obj))
    {
	switch (obj->o_type)
	{
	    case FOOD:
		worth = 2 * obj->o_count;
	    when WEAPON:
		worth = weap_info[obj->o_which].oi_worth;
		worth *= 3 * (obj->o_hplus + obj->o_dplus) + obj->o_count;
		obj->o_flags |= ISKNOW;
	    when ARMOR:
		worth = arm_info[obj->o_which].oi_worth;
		worth += (9 - obj->o_arm) * 100;
		worth += (10 * (a_class[obj->o_which] - obj->o_arm));
		obj->o_flags |= ISKNOW;
	    when SCROLL:
		worth = scr_info[obj->o_which].oi_worth;
		worth *= obj->o_count;
		op = &scr_info[obj->o_which];
		if (!op->oi_know)
		    worth /= 2;
		op->oi_know = TRUE;
	    when POTION:
		worth = pot_info[obj->o_which].oi_worth;
		worth *= obj->o_count;
		op = &pot_info[obj->o_which];
		if (!op->oi_know)
		    worth /= 2;
		op->oi_know = TRUE;
	    when RING:
		op = &ring_info[obj->o_which];
		worth = op->oi_worth;
		if (obj->o_which == R_ADDSTR || obj->o_which == R_ADDDAM ||
		    obj->o_which == R_PROTECT || obj->o_which == R_ADDHIT)
		{
			if (obj->o_arm > 0)
			    worth += obj->o_arm * 100;
			else
			    worth = 10;
		}
		if (!(obj->o_flags & ISKNOW))
		    worth /= 2;
		obj->o_flags |= ISKNOW;
		op->oi_know = TRUE;
	    when STICK:
		op = &ws_info[obj->o_which];
		worth = op->oi_worth;
		worth += 20 * obj->o_charges;
		if (!(obj->o_flags & ISKNOW))
		    worth /= 2;
		obj->o_flags |= ISKNOW;
		op->oi_know = TRUE;
	    when AMULET:
		worth = 1000;
	}
	if (worth < 0)
	    worth = 0;
        char line[MAXSTR];
        snprintf(line, sizeof line, "%c) %5d  %s", obj->o_packch, worth, inv_name(obj, FALSE));
        if (row == STATLINE - 1) {
            write_result_text(STATLINE, lang_text(TXT_HINT_CONTINUE_SPACE));
            refresh_game_window(game_screen);
            wait_for(' ');
            wclear(game_screen);
            clear_game_text();
            write_result_text(0, lang_text(TXT_END_VALUE_ITEM));
            row = 1;
        }
        write_result_text(row++, line);
	purse += worth;
    }
    snprintf(prbuf, MAXSTR, lang_text(TXT_END_VALUE_GOLD), oldpurse);
    write_result_text(row, prbuf);
    refresh_game_window(game_screen);
    score(purse, 2, ' ');
    finish_game();
}

/*
 * killname:
 *	Convert a code to a monster name
 */
char *
killname(char monster, bool article)
{
    const char *name;
    if (monster >= 'A' && monster <= 'Z')
        name = monster_name(monster);
    else {
        switch (monster) {
        case 'a': name = lang_text(TXT_TRAP_ARROW_NAME); article = FALSE; break;
        case 'b': name = lang_text(TXT_DEATH_BOLT); break;
        case 'd': name = lang_text(TXT_TRAP_DART_NAME); article = FALSE; break;
        case 'h': name = lang_text(TXT_DEATH_COLD); break;
        case 's': name = lang_text(TXT_DEATH_STARVATION); break;
        default: name = lang_text(TXT_DEATH_UNKNOWN); break;
        }
    }

    const char *prefix = "";
    if (article && lang_current() == LANG_EN && monster != 'h' && monster != 's')
        prefix = strchr("aeiou", name[0]) ? "an " : "a ";
    snprintf(prbuf, MAXSTR, "%s%s", prefix, name);
    return prbuf;
}

/*
 * death_monst:
 *	Return a monster appropriate for a random death.
 */
char
death_monst()
{
    static char poss[] =
    {
	'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L',
	'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X',
	'Y', 'Z', 'a', 'b', 'h', 'd', 's',
	' '	/* This is provided to generate the "Wally the Wonder Badger"
		   message for killer */
    };

    return poss[rnd(sizeof poss / sizeof (char))];
}
