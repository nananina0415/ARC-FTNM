/*
 * hero movement commands
 *
 * @(#)move.c	4.49 (Berkeley) 02/05/99
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#include <curses.h>
#include <ctype.h>
#include "core/rogue.h"

/*
 * used to hold the new hero position
 */

coord nh;
static coord player_facing = {.x = 1};

void reset_player_facing(void)
{
    player_facing = (coord){.x = 1};
}

coord player_facing_direction(void)
{
    return player_facing;
}

void attack_facing(void)
{
    coord target = {.y = hero.y + player_facing.y, .x = hero.x + player_facing.x};
    if (!monster_at(target.y, target.x) || !diag_ok(&hero, &target)) {
        after = FALSE;
        return;
    }
    fight(&target, cur_weapon, FALSE);
}

static bool movement_target_open(coord target)
{
    if (!diag_ok(&hero, &target))
        return FALSE;
    int symbol = dungeon_symbol_at(target.y, target.x);
    return symbol != ' ' && symbol != '|' && symbol != '-';
}

bool direction_open(int key)
{
    coord target = hero;
    switch (key) {
    case 'h': --target.x; break;
    case 'j': ++target.y; break;
    case 'k': --target.y; break;
    case 'l': ++target.x; break;
    default: return FALSE;
    }
    return movement_target_open(target);
}

/*
 * do_run:
 *	Start the hero running
 */

void
do_run(char ch)
{
    running = TRUE;
    after = FALSE;
    runch = ch;
    door_stop = !on(player, ISBLIND);
    firstmove = TRUE;
}

/*
 * do_move:
 *	Check to see that a move is legal.  If it is handle the
 * consequences (fighting, picking up, etc.)
 */

void
do_move(int dy, int dx)
{
    char ch, fl;

    player_facing = (coord){.y = dy, .x = dx};
    firstmove = FALSE;
    if (no_move)
    {
	no_move--;
	msg(lang_text(TXT_TRAP_STILL_CAUGHT));
	return;
    }
    /*
     * Do a confused move (maybe)
     */
    if (on(player, ISHUH) && rnd(5) != 0)
    {
	nh = *rndmove(&player);
	if (ce(nh, hero))
	{
	    after = FALSE;
	    running = FALSE;
	    to_death = FALSE;
	    return;
	}
    }
    else
    {
over:
	nh.y = hero.y + dy;
	nh.x = hero.x + dx;
	if (dy && dx && !movement_target_open(nh)) {
	    if (movement_target_open((coord){.y = hero.y, .x = nh.x}))
		nh.y = hero.y;
	    else if (movement_target_open((coord){.y = nh.y, .x = hero.x}))
		nh.x = hero.x;
	}
	player_facing = (coord){.y = nh.y - hero.y, .x = nh.x - hero.x};
    }

    /*
     * Check if he tried to move off the screen or make an illegal
     * diagonal move, and stop him if he did.
     */
    if (nh.x < 0 || nh.x >= NUMCOLS || nh.y <= 0 || nh.y >= NUMLINES - 1)
	goto hit_bound;
    if (!diag_ok(&hero, &nh))
    {
	after = FALSE;
	running = FALSE;
	return;
    }
    if (running && ce(hero, nh))
	after = running = FALSE;
    fl = terrain_flags(nh.y, nh.x);
    ch = dungeon_symbol_at(nh.y, nh.x);
    if (!(fl & F_REAL) && ch == FLOOR)
    {
	if (!on(player, ISLEVIT))
	{
	    set_terrain(nh.y, nh.x, TERRAIN_TRAP);
	    ch = TRAP;
	    mark_terrain(nh.y, nh.x, F_REAL);
	}
    }
    else if (on(player, ISHELD) && ch != 'F')
    {
	msg(lang_text(TXT_TRAP_HELD));
	return;
    }
    switch (ch)
    {
	case ' ':
	case '|':
	case '-':
hit_bound:
	    if (passgo && running && (proom->r_flags & ISGONE)
		&& !on(player, ISBLIND))
	    {
		bool	b1, b2;

		switch (runch)
		{
		    case 'h':
		    case 'l':
			b1 = (bool)(hero.y != 1 && turn_ok(hero.y - 1, hero.x));
			b2 = (bool)(hero.y != NUMLINES - 2 && turn_ok(hero.y + 1, hero.x));
			if (!(b1 ^ b2))
			    break;
			if (b1)
			{
			    runch = 'k';
			    dy = -1;
			}
			else
			{
			    runch = 'j';
			    dy = 1;
			}
			dx = 0;
			turnref();
			goto over;
		    case 'j':
		    case 'k':
			b1 = (bool)(hero.x != 0 && turn_ok(hero.y, hero.x - 1));
			b2 = (bool)(hero.x != NUMCOLS - 1 && turn_ok(hero.y, hero.x + 1));
			if (!(b1 ^ b2))
			    break;
			if (b1)
			{
			    runch = 'h';
			    dx = -1;
			}
			else
			{
			    runch = 'l';
			    dx = 1;
			}
			dy = 0;
			turnref();
			goto over;
		}
	    }
	    running = FALSE;
	    after = FALSE;
	    break;
	case DOOR:
	    running = FALSE;
	    if (terrain_flags(hero.y, hero.x) & F_PASS)
		enter_room(&nh);
	    goto move_stuff;
	case TRAP:
	    ch = be_trapped(&nh);
	    if (ch == T_DOOR || ch == T_TELEP)
		return;
	    goto move_stuff;
	case PASSAGE:
	    /*
	     * when you're in a corridor, you don't know if you're in
	     * a maze room or not, and there ain't no way to find out
	     * if you're leaving a maze room, so it is necessary to
	     * always recalculate proom.
	     */
	    proom = roomin(&hero);
	    goto move_stuff;
	case FLOOR:
	    if (!(fl & F_REAL))
		be_trapped(&hero);
	    goto move_stuff;
	case STAIRS:
	    seenstairs = TRUE;
	    /* FALLTHROUGH */
	default:
	    running = FALSE;
	    if (isupper(ch) || monster_at(nh.y, nh.x))
		fight(&nh, cur_weapon, FALSE);
	    else
	    {
		if (ch != STAIRS)
		    take = ch;
move_stuff:
		mvwaddch(game_screen, hero.y, hero.x, floor_at());
		if ((fl & F_PASS) && ground_symbol_at(oldpos.y, oldpos.x) == DOOR)
		    leave_room(&nh);
		hero = nh;
	    }
    }
}

/*
 * turn_ok:
 *	Decide whether it is legal to turn onto the given space
 */
bool
turn_ok(int y, int x)
{

    return (terrain_at(y, x) == TERRAIN_DOOR
	|| (terrain_flags(y, x) & (F_REAL|F_PASS)) == (F_REAL|F_PASS));
}

/*
 * turnref:
 *	Decide whether to refresh at a passage turning or not
 */

void
turnref()
{

    if (!(terrain_flags(hero.y, hero.x) & F_SEEN))
    {
	if (jump)
	{
	    leaveok(game_screen, TRUE);
	    refresh_game_window(game_screen);
	    leaveok(game_screen, FALSE);
	}
	mark_terrain(hero.y, hero.x, F_SEEN);
    }
}

/*
 * door_open:
 *	Called to illuminate a room.  If it is dark, remove anything
 *	that might move.
 */

void
door_open(struct room *rp)
{
    int y, x;

    if (!(rp->r_flags & ISGONE))
	for (y = rp->r_pos.y; y < rp->r_pos.y + rp->r_max.y; y++)
	    for (x = rp->r_pos.x; x < rp->r_pos.x + rp->r_max.x; x++)
		if (isupper(dungeon_symbol_at(y, x)))
		    wake_monster(y, x);
}

/*
 * be_trapped:
 *	The guy stepped on a trap.... Make him pay.
 */
char
be_trapped(coord *tc)
{
    THING *arrow;
    char tr;

    if (on(player, ISLEVIT))
	return T_RUST;	/* anything that's not a door or teleport */
    running = FALSE;
    count = FALSE;
    set_terrain(tc->y, tc->x, TERRAIN_TRAP);
    tr = terrain_flags(tc->y, tc->x) & F_TMASK;
    mark_terrain(tc->y, tc->x, F_SEEN);
    switch (tr)
    {
	case T_DOOR:
	    level++;
	    new_level();
	    msg(lang_text(TXT_TRAP_FELL));
	when T_BEAR:
	    no_move += BEARTIME;
	    msg(lang_text(TXT_TRAP_CAUGHT));
        when T_MYST:
            switch(rnd(11))
            {
                case 0: msg(lang_text(TXT_TRAP_OTHER_DIMENSION));
                when 1: msg(lang_text(TXT_TRAP_LIGHT_CHANGED), lang_material(rainbow[rnd(cNCOLORS)]));
                when 2: msg(lang_text(TXT_TRAP_NECK_STINGS));
                when 3: msg(lang_text(TXT_TRAP_COLORFUL_LINES));
                when 4: msg(lang_text(TXT_TRAP_LIGHT_FLASH), lang_material(rainbow[rnd(cNCOLORS)]));
                when 5: msg(lang_text(TXT_TRAP_OBJECT_WHOOSH));
                when 6: msg(lang_text(TXT_TRAP_ARMOR_SPARKS), lang_material(rainbow[rnd(cNCOLORS)]));
                when 7: msg(lang_text(TXT_TRAP_THIRSTY));
                when 8: msg(lang_text(TXT_TRAP_TIME_SPEEDS_UP));
                when 9: msg(lang_text(TXT_TRAP_TIME_SLOWS));
                when 10: msg(lang_text(TXT_TRAP_BAG_CHANGED_COLOR), lang_material(rainbow[rnd(cNCOLORS)]));
            }
	when T_SLEEP:
	    no_command += SLEEPTIME;
	    player.t_flags &= ~ISRUN;
	    msg(lang_text(TXT_TRAP_SLEEP_MIST));
	when T_ARROW:
	    if (swing(pstats.s_lvl - 1, pstats.s_arm, 1))
	    {
		pstats.s_hpt -= roll(1, 6);
		if (pstats.s_hpt <= 0)
		{
		    msg(lang_text(TXT_TRAP_ARROW_FATAL));
		    death('a');
		}
		else
		    msg(lang_text(TXT_TRAP_ARROW_HIT));
	    }
	    else
	    {
		arrow = new_item();
		init_weapon(arrow, ARROW);
		arrow->o_count = 1;
		arrow->o_pos = hero;
		fall(arrow, FALSE);
		msg(lang_text(TXT_TRAP_ARROW_MISS));
	    }
	when T_TELEP:
	    /*
	     * since the hero's leaving, look() won't put a TRAP
	     * down for us, so we have to do it ourself
	     */
	    teleport();
	    mvwaddch(game_screen, tc->y, tc->x, TRAP);
	when T_DART:
	    if (!swing(pstats.s_lvl+1, pstats.s_arm, 1))
		msg(lang_text(TXT_TRAP_DART_MISS));
	    else
	    {
		pstats.s_hpt -= roll(1, 4);
		if (pstats.s_hpt <= 0)
		{
		    msg(lang_text(TXT_TRAP_DART_FATAL));
		    death('d');
		}
		if (!ISWEARING(R_SUSTSTR) && !save(VS_POISON))
		    chg_str(-1);
		msg(lang_text(TXT_TRAP_DART_HIT));
	    }
	when T_RUST:
	    msg(lang_text(TXT_TRAP_RUST_WATER));
	    rust_armor(cur_armor);
    }
    flush_type();
    return tr;
}

/*
 * rndmove:
 *	Move in a random direction if the monster/person is confused
 */
coord *
rndmove(THING *who)
{
    THING *obj;
    int x, y;
    char ch;
    static coord ret;  /* what we will be returning */

    y = ret.y = who->t_pos.y + rnd(3) - 1;
    x = ret.x = who->t_pos.x + rnd(3) - 1;
    /*
     * Now check to see if that's a legal move.  If not, don't move.
     * (I.e., bump into the wall or whatever)
     */
    if (y == who->t_pos.y && x == who->t_pos.x)
	return &ret;
    if (!diag_ok(&who->t_pos, &ret))
	goto bad;
    else
    {
	ch = dungeon_symbol_at(y, x);
	if (!step_ok(ch))
	    goto bad;
	if (ch == SCROLL)
	{
	    for (obj = lvl_obj; obj != NULL; obj = next(obj))
		if (y == obj->o_pos.y && x == obj->o_pos.x)
		    break;
	    if (obj != NULL && obj->o_which == S_SCARE)
		goto bad;
	}
    }
    return &ret;

bad:
    ret = who->t_pos;
    return &ret;
}

/*
 * rust_armor:
 *	Rust the given armor, if it is a legal kind to rust, and we
 *	aren't wearing a magic ring.
 */

void
rust_armor(THING *arm)
{
    if (arm == NULL || arm->o_type != ARMOR || arm->o_which == LEATHER ||
	arm->o_arm >= 9)
	    return;

    if ((arm->o_flags & ISPROT) || ISWEARING(R_SUSTARM))
    {
	if (!to_death)
	    msg(lang_text(TXT_TRAP_RUST_RESISTED));
    }
    else
    {
	arm->o_arm++;
	if (!terse)
	    msg(lang_text(TXT_TRAP_ARMOR_WEAKENING));
	else
	    msg(lang_text(TXT_TRAP_ARMOR_WEAKENED));
    }
}
