/*
 * All the daemon and fuse functions are in here
 *
 * @(#)daemons.c	4.24 (Berkeley) 02/05/99
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#include <curses.h>
#include "core/rogue.h"

/*
 * doctor:
 *	A healing daemon that restors hit points after rest
 */
void
doctor()
{
    register int lv, ohp;

    lv = pstats.s_lvl;
    ohp = pstats.s_hpt;
    quiet++;
    if (lv < 8)
    {
	if (quiet + (lv << 1) > 20)
	    pstats.s_hpt++;
    }
    else
	if (quiet >= 3)
	    pstats.s_hpt += rnd(lv - 7) + 1;
    if (ISRING(LEFT, R_REGEN))
	pstats.s_hpt++;
    if (ISRING(RIGHT, R_REGEN))
	pstats.s_hpt++;
    if (ohp != pstats.s_hpt)
    {
	if (pstats.s_hpt > max_hp)
	    pstats.s_hpt = max_hp;
	quiet = 0;
    }
}

/*
 * Swander:
 *	Called when it is time to start rolling for wandering monsters
 */
void
swander()
{
    start_daemon(rollwand, 0, BEFORE);
}

/*
 * rollwand:
 *	Called to roll to see if a wandering monster starts up
 */
int between = 0;
void
rollwand()
{

    if (++between >= 4)
    {
	if (roll(1, 6) == 4)
	{
	    wanderer();
	    kill_daemon(rollwand);
	    fuse(swander, 0, WANDERTIME, BEFORE);
	}
	between = 0;
    }
}

/*
 * unconfuse:
 *	Release the poor player from his confusion
 */
void
unconfuse()
{
    player.t_flags &= ~ISHUH;
    msg(lang_text(TXT_EFFECT_SUBSIDES), choose_str(lang_text(TXT_EFFECT_WOOZINESS), lang_text(TXT_EFFECT_CONFUSION)));
}

/*
 * unsee:
 *	Turn off the ability to see invisible
 */
void
unsee()
{
    register THING *th;

    for (th = mlist; th != NULL; th = next(th))
	if (on(*th, ISINVIS) && see_monst(th))
	    mvwaddch(game_screen, th->t_pos.y, th->t_pos.x, th->t_oldch);
    player.t_flags &= ~CANSEE;
}

/*
 * sight:
 *	He gets his sight back
 */
void
sight()
{
    if (on(player, ISBLIND))
    {
	extinguish(sight);
	player.t_flags &= ~ISBLIND;
	if (!(proom->r_flags & ISGONE))
	    enter_room(&hero);
	msg(choose_str(lang_text(TXT_VISION_AWE),
		       lang_text(TXT_VISION_RESTORED)));
    }
}

/*
 * nohaste:
 *	End the hasting
 */
void
nohaste()
{
    player.t_flags &= ~ISHASTE;
    msg(lang_text(TXT_MOVEMENT_SLOWER));
}

/*
 * stomach:
 *	Digest the hero's food
 */
void
stomach()
{
    register int oldfood;
    int orig_hungry = hungry_state;

    if (food_left <= 0)
    {
	if (food_left-- < -STARVETIME)
	    death('s');
	/*
	 * the hero is fainting
	 */
	if (no_command || rnd(5) != 0)
	    return;
	no_command += rnd(8) + 4;
	hungry_state = 3;
	if (!terse)
	    addmsg(choose_str(lang_text(TXT_HUNGER_UNBEARABLE),
			      lang_text(TXT_HUNGER_STRENGTH_DRAINED)));
	msg(choose_str(lang_text(TXT_HUNGER_FAINTED), lang_text(TXT_HUNGER_FAINTED)));
    }
    else
    {
	oldfood = food_left;
	food_left -= ring_eat(LEFT) + ring_eat(RIGHT) + 1 - amulet;

	if (food_left < MORETIME && oldfood >= MORETIME)
	{
	    hungry_state = 2;
	    msg(choose_str(lang_text(TXT_HUNGER_CAN_BARELY_MOVE),
			   lang_text(TXT_HUNGER_WEAKENING)));
	}
	else if (food_left < 2 * MORETIME && oldfood >= 2 * MORETIME)
	{
	    hungry_state = 1;
	    if (terse)
		msg(choose_str(lang_text(TXT_HUNGER_FEELS_HUNGRY), lang_text(TXT_HUNGER_FEELS_HUNGRY)));
	    else
		msg(choose_str(lang_text(TXT_HUNGER_NEED_FOOD),
			       lang_text(TXT_HUNGER_GETTING_HUNGRY)));
	}
    }
    if (hungry_state != orig_hungry) { 
        player.t_flags &= ~ISRUN; 
        running = FALSE; 
        to_death = FALSE; 
        count = 0; 
    } 
}

/*
 * come_down:
 *	Take the hero down off her acid trip.
 */
void
come_down()
{
    register THING *tp;
    register bool seemonst;

    if (!on(player, ISHALU))
	return;

    kill_daemon(visuals);
    player.t_flags &= ~ISHALU;

    if (on(player, ISBLIND))
	return;

    /*
     * undo the things
     */
    for (tp = lvl_obj; tp != NULL; tp = next(tp))
	if (cansee(tp->o_pos.y, tp->o_pos.x))
	    mvwaddch(game_screen, tp->o_pos.y, tp->o_pos.x, tp->o_type);

    /*
     * undo the monsters
     */
    seemonst = on(player, SEEMONST);
    for (tp = mlist; tp != NULL; tp = next(tp))
    {
	wmove(game_screen, tp->t_pos.y, tp->t_pos.x);
	if (cansee(tp->t_pos.y, tp->t_pos.x))
	    if (!on(*tp, ISINVIS) || on(player, CANSEE))
		waddch(game_screen, tp->t_disguise);
	    else
		waddch(game_screen, ground_symbol_at(tp->t_pos.y, tp->t_pos.x));
	else if (seemonst)
	{
	    wstandout(game_screen);
	    waddch(game_screen, tp->t_type);
	    wstandend(game_screen);
	}
    }
    msg(lang_text(TXT_HALLUCINATION_ENDS));
}

/*
 * visuals:
 *	change the characters for the player
 */
void
visuals()
{
    register THING *tp;
    register bool seemonst;

    if (!after || (running && jump))
	return;
    /*
     * change the things
     */
    for (tp = lvl_obj; tp != NULL; tp = next(tp))
	if (cansee(tp->o_pos.y, tp->o_pos.x))
	    mvwaddch(game_screen, tp->o_pos.y, tp->o_pos.x, rnd_thing());

    /*
     * change the stairs
     */
    if (!seenstairs && cansee(stairs.y, stairs.x))
	mvwaddch(game_screen, stairs.y, stairs.x, rnd_thing());

    /*
     * change the monsters
     */
    seemonst = on(player, SEEMONST);
    for (tp = mlist; tp != NULL; tp = next(tp))
    {
	wmove(game_screen, tp->t_pos.y, tp->t_pos.x);
	if (see_monst(tp))
	{
	    if (tp->t_type == MONSTER_XEROC && tp->t_disguise != 'X')
		waddch(game_screen, rnd_thing());
	    else
		waddch(game_screen, rnd(26) + 'A');
	}
	else if (seemonst)
	{
	    wstandout(game_screen);
	    waddch(game_screen, rnd(26) + 'A');
	    wstandend(game_screen);
	}
    }
}

/*
 * land:
 *	Land from a levitation potion
 */
void
land()
{
    player.t_flags &= ~ISLEVIT;
    msg(choose_str(lang_text(TXT_LEVITATION_LANDED_SUDDENLY),
		   lang_text(TXT_LEVITATION_LANDED)));
}
