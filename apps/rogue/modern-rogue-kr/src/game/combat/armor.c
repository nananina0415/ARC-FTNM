/*
 * This file contains misc functions for dealing with armor
 * @(#)armor.c	4.14 (Berkeley) 02/05/99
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
 * wear:
 *	The player wants to wear something, so let him/her put it on.
 */
void
wear(THING *selected_item)
{
    register THING *obj;
    register char *sp;

    if ((obj = selected_item ? selected_item : get_item(lang_text(TXT_ITEM_ACTION_WEAR), ARMOR)) == NULL)
	return;
    if (cur_armor != NULL)
    {
	msg(lang_text(TXT_ARMOR_TAKE_OFF_FIRST));
	after = FALSE;
	return;
    }
    if (obj->o_type != ARMOR)
    {
	msg(lang_text(TXT_ARMOR_WRONG_ITEM));
	return;
    }
    waste_time();
    obj->o_flags |= ISKNOW;
    sp = inv_name(obj, TRUE);
    cur_armor = obj;
    msg(lang_text(TXT_ARMOR_WORN), sp);
}

/*
 * take_off:
 *	Get the armor off of the players back
 */
void
take_off(THING *selected_item)
{
    register THING *obj;

    obj = selected_item ? selected_item : cur_armor;
    if (obj == NULL)
    {
	after = FALSE;
	msg(lang_text(TXT_ARMOR_NONE));
	return;
    }
    if (!dropcheck(obj)) {
	if (selected_item)
	    after = FALSE;
	return;
    }
    msg(lang_text(TXT_ARMOR_REMOVED), obj->o_packch, inv_name(obj, TRUE));
}

/*
 * waste_time:
 *	Do nothing but let other things happen
 */
void
waste_time()
{
    advance_game_turn();
    do_daemons(BEFORE);
    do_fuses(BEFORE);
    do_daemons(AFTER);
    do_fuses(AFTER);
}
