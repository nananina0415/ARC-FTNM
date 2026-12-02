/*
 * Read and execute the user commands
 *
 * @(#)command.c	4.73 (Berkeley) 08/06/83
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#include <stdlib.h>
#include <string.h>
#include <curses.h>
#include <ctype.h>
#include "rogue.h"
#include "core/save_slot.h"
#include "game/ui/status_panel.h"
#include "platform/pixel_display.h"

static void search_nearby(bool report_results);

static char read_turn_command(bool allow_panel, THING **selected_item)
{
    for (;;) {
        pixel_movement_input(allow_panel);
        int key = readchar_timeout(-1);
        if (key == PIXEL_DEBUG_ROOM) {
            show_debug_room();
            pixel_movement_input(FALSE);
            continue;
        }
        char ch = (char)key;
        pixel_movement_input(FALSE);
        if (ch == 'g' && pixel_toggle_debug_grid())
            continue;
        if (allow_panel && (ch == '\t' || ch == 'i' || ch == 'o' || ch == '?' || ch == '/')) {
            enum panel_entry entry = PANEL_TABS;
            switch (ch) {
            case 'i': entry = PANEL_INVENTORY; break;
            case 'o': entry = PANEL_OPTIONS; break;
            case '?': entry = PANEL_CONTROLS; break;
            case '/': entry = PANEL_HELP; break;
            }

            ch = read_panel_command(entry, selected_item);
            if (!ch)
                continue;
        }
        return ch;
    }
}

static char countch, direction;
static bool player_action_pending;

void finish_player_action(void)
{
    if (player_action_pending && after)
        advance_game_turn();
    player_action_pending = FALSE;
}

void reset_game_command(void)
{
    countch = direction = '\0';
    player_action_pending = FALSE;
}

/*
 * command:
 *	Process the user commands
 */
void
command()
{
    register char ch;
    register int ntimes = 1;			/* Number of player moves */
    int flags;
    THING *mp;
    bool newcount;

    if (on(player, ISHASTE))
	ntimes++;
    /*
     * Let the daemons start up
     */
    do_daemons(BEFORE);
    do_fuses(BEFORE);
    while (ntimes--)
    {
	THING *selected_item = NULL;
	again = FALSE;
	if (has_hit)
	{
	    endmsg();
	    has_hit = FALSE;
	}
	/*
	 * these are illegal things for the player to be, so if any are
	 * set, someone's been poking in memeory
	 */
	if (on(player, ISSLOW|ISGREED|ISINVIS|ISREGEN|ISTARGET))
	    exit(1);

	look(TRUE);
	if (!running)
	    door_stop = FALSE;
	status();
	lastscore = purse;
	wmove(game_screen, hero.y, hero.x);
	if (!((running || count) && jump))
	    refresh_game_window(game_screen);			/* Draw screen */
	take = 0;
	after = TRUE;
	/*
	 * Read command or continue run
	 */
#ifdef MASTER
	if (wizard)
	    noscore = TRUE;
#endif
	if (!no_command)
	{
	    if (running || to_death)
		ch = runch;
	    else if (count)
		ch = countch;
	    else
	    {
		ch = read_turn_command(TRUE, &selected_item);
		move_on = FALSE;
	    }
	}
	else
	    ch = '.';
	archive_game_messages();
	player_action_pending = TRUE;
	if (no_command)
	{
	    if (--no_command == 0)
	    {
		player.t_flags |= ISRUN;
		msg(lang_text(TXT_MOVE_AGAIN));
	    }
	}
	else
	{
	    /*
	     * check for prefixes
	     */
	    newcount = FALSE;
	    if (isdigit(ch))
	    {
		count = 0;
		newcount = TRUE;
		while (isdigit(ch))
		{
		    count = count * 10 + (ch - '0');
		    if (count > 255)
			count = 255;
		    ch = read_turn_command(FALSE, &selected_item);
		}
		countch = ch;
		/*
		 * turn off count for commands which don't make sense
		 * to repeat
		 */
		switch (ch)
		{
		    case CTRL('B'): case CTRL('H'): case CTRL('J'):
		    case CTRL('K'): case CTRL('L'): case CTRL('N'):
		    case CTRL('U'): case CTRL('Y'):
		    case '.': case 'a': case 'A': case ';': case 'b': case 'h': case 'j':
		    case 'k': case 'l': case 'm': case 'n': case 'q':
		    case 'r': case 's': case 't': case 'u': case 'y':
		    case 'z': case 'B': case 'C': case 'H': case 'I':
		    case 'J': case 'K': case 'L': case 'N': case 'U':
		    case 'Y':
#ifdef MASTER
		    case CTRL('D'): case CTRL('A'):
#endif
			break;
		    default:
			count = 0;
		}
	    }
	    /*
	     * execute a command
	     */
	    if (count && !running)
		count--;
	    if (ch != ';' && ch != ESCAPE && !(running || count || to_death))
	    {
		l_last_comm = last_comm;
		l_last_dir = last_dir;
		l_last_pick = last_pick;
		last_comm = selected_item ? 'i' : ch;
		last_dir = '\0';
		last_pick = NULL;
	    }
over:
	    switch (ch)
	    {
		case ',': {
		    THING *obj = NULL;
		    int found = 0;
		    for (obj = lvl_obj; obj != NULL; obj = next(obj))
    			{
			    if (obj->o_pos.y == hero.y && obj->o_pos.x == hero.x)
			    {
				found=1;
				break;
			    }
    			}

		    if (found) {
			if (levit_check())
			    ;
			else
			    pick_up((char)obj->o_type);
		    }
		    else
			msg(lang_text(TXT_PICKUP_NOTHING));
		}
		when '!': shell();
		when 'h': do_move(0, -1);
		when 'j': do_move(1, 0);
		when 'k': do_move(-1, 0);
		when 'l': do_move(0, 1);
		when 'y': do_move(-1, -1);
		when 'u': do_move(-1, 1);
		when 'b': do_move(1, -1);
		when 'n': do_move(1, 1);
		when 'H': do_run('h');
		when 'J': do_run('j');
		when 'K': do_run('k');
		when 'L': do_run('l');
		when 'Y': do_run('y');
		when 'U': do_run('u');
		when 'B': do_run('b');
		when 'N': do_run('n');
		when CTRL('H'): case CTRL('J'): case CTRL('K'): case CTRL('L'):
		case CTRL('Y'): case CTRL('U'): case CTRL('B'): case CTRL('N'):
		{
		    if (count && !newcount)
			ch = direction;
		    else
		    {
			ch += ('A' - CTRL('A'));
			direction = ch;
		    }
		    goto over;
		}
		when 'F':
		    kamikaze = TRUE;
		    /* FALLTHROUGH */
		case 'f':
		    if (!get_dir())
		    {
			after = FALSE;
			break;
		    }
		    delta.y += hero.y;
		    delta.x += hero.x;
		    if ( ((mp = monster_at(delta.y, delta.x)) == NULL)
			|| ((!see_monst(mp)) && !on(player, SEEMONST)))
		    {
			msg(lang_text(TXT_NO_MONSTER_THERE));
			after = FALSE;
		    }
		    else if (diag_ok(&hero, &delta))
		    {
			to_death = TRUE;
			max_hit = 0;
			mp->t_flags |= ISTARGET;
			runch = ch = dir_ch;
			goto over;
		    }
		when 't':
		    if (!get_dir())
			after = FALSE;
		    else
			missile(delta.y, delta.x, selected_item);
		when 'a': case 'A': attack_facing();
		when ';':
		    if (last_comm == '\0')
		    {
			msg(lang_text(TXT_COMMAND_NONE));
			after = FALSE;
		    }
		    else
		    {
			ch = last_comm;
			again = TRUE;
			goto over;
		    }
		when 'q': quaff(selected_item);
		when 'Q':
		    after = FALSE;
		    q_comm = TRUE;
		    quit(0);
		    q_comm = FALSE;
		when 'i': case 'o':
		    again = FALSE;
		    ch = read_panel_command(ch == 'i' ? PANEL_INVENTORY : PANEL_OPTIONS, &selected_item);
		    if (ch)
			goto over;
		    after = FALSE;
		when 'I': after = FALSE; picky_inven();
		when 'd': drop(selected_item);
		when 'r': read_scroll(selected_item);
		when 'e': eat(selected_item);
		when 'w': wield(selected_item);
		when 'W': wear(selected_item);
		when 'T': take_off(selected_item);
		when 'P': ring_on(selected_item);
		when 'R': ring_off(selected_item);
		when 'c': call(selected_item); after = FALSE;
		when '>': after = FALSE; d_level();
		when '<': after = FALSE; u_level();
		when '?': case '/':
		    ch = read_panel_command(ch == '?' ? PANEL_CONTROLS : PANEL_HELP, &selected_item);
		    if (ch)
			goto over;
		    after = FALSE;
		when 's': search_nearby(TRUE);
		when 'z':
		    if (selected_item || get_dir())
			do_zap(selected_item);
		    else
			after = FALSE;
		when 'D': after = FALSE; discovered();
		when CTRL('P'): after = FALSE; msg("%s", huh);
		when CTRL('R'):
		    after = FALSE;
		    clearok(curscr,TRUE);
		    refresh_game_window(game_screen);
		when 'v':
		    after = FALSE;
		    msg(lang_text(TXT_VERSION_DISPLAY), release);
		when 'S': 
		    after = FALSE;
		    save_game();
		    archive_game_messages();
		    ch = read_panel_command(PANEL_MESSAGES_TABS, &selected_item);
		    if (ch)
			goto over;
		when '.': ;			/* Rest command */
		when ' ': after = FALSE;	/* "Legal" illegal command */
		when '^':
		    after = FALSE;
		    if (get_dir()) {
			delta.y += hero.y;
			delta.x += hero.x;
			flags = terrain_flags(delta.y, delta.x);
			if (ground_symbol_at(delta.y, delta.x) != TRAP)
			    msg(lang_text(TXT_NO_TRAP_THERE));
			else if (on(player, ISHALU))
			    msg(lang_text(TXT_FOUND_TRAP), lang_text(tr_name[rnd(NTRAPS)]));
			else {
			    msg(lang_text(TXT_FOUND_TRAP), lang_text(tr_name[flags & F_TMASK]));
			    if (!(terrain_flags(delta.y, delta.x) & F_SEEN)) {
				mark_terrain(delta.y, delta.x, F_SEEN);
				mark_save_changed();
			    }
			}
		    }
#ifdef MASTER
		when '+':
		    after = FALSE;
		    if (wizard)
		    {
			wizard = FALSE;
			turn_see(TRUE);
			msg(lang_text(TXT_NOT_WIZARD));
		    }
		    else
		    {
			wizard = passwd();
			if (wizard) 
			{
			    noscore = TRUE;
			    turn_see(FALSE);
			    msg(lang_text(TXT_WIZARD_WELCOME), dnum);
			}
			else
			    msg(lang_text(TXT_WIZARD_DENIED));
		    }
#endif
		when ESCAPE:	/* Escape */
		    door_stop = FALSE;
		    count = 0;
		    after = FALSE;
		    again = FALSE;
		when 'm':
		    move_on = TRUE;
		    if (!get_dir())
			after = FALSE;
		    else
		    {
			ch = dir_ch;
			countch = dir_ch;
			goto over;
		    }
		when ')': current(cur_weapon, TXT_ITEM_WEAPON);
		when ']': current(cur_armor, TXT_ITEM_ARMOR);
		when '=':
		    current(cur_ring[LEFT], TXT_EQUIPMENT_LEFT_RING);
		    current(cur_ring[RIGHT], TXT_EQUIPMENT_RIGHT_RING);
		when '@':
		    stat_msg = TRUE;
		    status();
		    stat_msg = FALSE;
		    after = FALSE;
		otherwise:
		    after = FALSE;
#ifdef MASTER
		    if (wizard) switch (ch)
		    {
			case '|': msg("@ %d,%d", hero.y, hero.x);
			when 'C': create_obj();
			when '$': msg(lang_text(TXT_WIZARD_PACK_COUNT), inpack);
			when CTRL('G'): inventory(lvl_obj, 0);
			when CTRL('W'): whatis(FALSE, 0);
			when CTRL('D'): level++; new_level();
			when CTRL('A'): level--; new_level();
			when CTRL('F'): show_map();
			when CTRL('T'): teleport();
			when CTRL('E'): msg(lang_text(TXT_WIZARD_FOOD_LEFT), food_left);
			when CTRL('C'): add_pass();
			when CTRL('X'): turn_see(on(player, SEEMONST));
			when CTRL('~'):
			{
			    THING *item;

			    if ((item = get_item(lang_text(TXT_ITEM_ACTION_CHARGE), STICK)) != NULL)
				item->o_charges = 10000;
			}
			when CTRL('I'):
			{
			    int i;
			    THING *obj;

			    for (i = 0; i < 9; i++)
				raise_level();
			    /*
			     * Give him a sword (+1,+1)
			     */
			    obj = new_item();
			    init_weapon(obj, TWOSWORD);
			    obj->o_hplus = 1;
			    obj->o_dplus = 1;
			    add_pack(obj, TRUE);
			    cur_weapon = obj;
			    /*
			     * And his suit of armor
			     */
			    obj = new_item();
			    obj->o_type = ARMOR;
			    obj->o_which = PLATE_MAIL;
			    obj->o_arm = -5;
			    obj->o_flags |= ISKNOW;
			    obj->o_count = 1;
			    obj->o_group = 0;
			    cur_armor = obj;
			    add_pack(obj, TRUE);
			}
			when '*' :
			    pr_list();
			otherwise:
			    illcom(ch);
		    }
		    else
#endif
			illcom(ch);
	    }
	    /*
	     * turn off flags if no longer needed
	     */
	    if (!running)
		door_stop = FALSE;
	}
	/*
	 * If he ran into something to take, let him pick it up.
	 */
	if (take != 0)
	    pick_up(take);
	if (!running)
	    door_stop = FALSE;
	finish_player_action();
	if (!after)
	    ntimes++;
    }
    do_daemons(AFTER);
    do_fuses(AFTER);
    if (ISRING(LEFT, R_SEARCH))
	search();
    else if (ISRING(LEFT, R_TELEPORT) && rnd(50) == 0)
	teleport();
    if (ISRING(RIGHT, R_SEARCH))
	search();
    else if (ISRING(RIGHT, R_TELEPORT) && rnd(50) == 0)
	teleport();
    maybe_auto_save();
}

/*
 * illcom:
 *	What to do with an illegal command
 */
void
illcom(int ch)
{
    save_msg = FALSE;
    count = 0;
    msg(lang_text(TXT_COMMAND_UNKNOWN), unctrl(ch));
    save_msg = TRUE;
}

/*
 * search:
 *	player gropes about him to find hidden things.
 */
void
search()
{
    search_nearby(FALSE);
}

static void search_nearby(bool report_results)
{
    static const char *const direction_marks[3][3] = {
        {"\xe2\x86\x96", "\xe2\x86\x91", "\xe2\x86\x97"},
        {"\xe2\x86\x90", "", "\xe2\x86\x92"},
        {"\xe2\x86\x99", "\xe2\x86\x93", "\xe2\x86\x98"}
    };
    bool reported_trap = FALSE;
    bool found_path = FALSE;
    register int y, x;
    register int flags;
    register int ey, ex;
    int probinc;
    bool found;

    ey = hero.y + 1;
    ex = hero.x + 1;
    probinc = (on(player, ISHALU) ? 3 : 0);
    probinc += (on(player, ISBLIND) ? 2 : 0);
    found = FALSE;
    for (y = hero.y - 1; y <= ey; y++) 
	for (x = hero.x - 1; x <= ex; x++)
	{
	    if (y == hero.y && x == hero.x)
		continue;
	    flags = terrain_flags(y, x);
	    if (!(flags & F_REAL))
		switch (ground_symbol_at(y, x))
		{
		    case '|':
		    case '-':
			if (rnd(5 + probinc) != 0)
			    break;
			set_terrain(y, x, TERRAIN_DOOR);
			found_path = TRUE;
			if (!report_results)
			    msg(lang_text(TXT_SECRET_DOOR_FOUND));
foundone:
			found = TRUE;
			mark_terrain(y, x, F_REAL);
			count = FALSE;
			running = FALSE;
			break;
		    case FLOOR:
			if (rnd(2 + probinc) != 0)
			    break;
			set_terrain(y, x, TERRAIN_TRAP);
			if (!report_results)
			    msg(lang_text(TXT_FOUND_TRAP),
				lang_text(tr_name[on(player, ISHALU) ? rnd(NTRAPS) : flags & F_TMASK]));
			mark_terrain(y, x, F_SEEN);
			goto foundone;
			break;
		    case ' ':
			if (rnd(3 + probinc) != 0)
			    break;
			set_terrain(y, x, TERRAIN_PASSAGE);
			found_path = TRUE;
			goto foundone;
		}
	    if (report_results && terrain_at(y, x) == TERRAIN_TRAP) {
		int trap = on(player, ISHALU) ? rnd(NTRAPS) : flags & F_TMASK;
		msg("%s: %s", direction_marks[y - hero.y + 1][x - hero.x + 1],
		    lang_text(tr_name[trap]));
		reported_trap = TRUE;
	    }
	}
    if (report_results) {
	if (!reported_trap)
	    msg(lang_text(TXT_NO_NEARBY_TRAPS));
	msg(lang_text(found_path ? TXT_HIDDEN_PATH_FOUND : TXT_HIDDEN_PATH_NOT_FOUND));
    }
    if (found)
	look(FALSE);
}

/*
 * help:
 *	Give single character help, or the whole mess if he wants it
 */
void
help()
{
    const struct localized_help *strp;
    register char helpch;
    register int numprint, cnt;
    msg(lang_text(TXT_HELP_KEY_PROMPT));
    helpch = readchar();
    mpos = 0;
    /*
     * If its not a *, print the right help string
     * or an error if he typed a funny character.
     */
    if (helpch != '*')
    {
	wmove(game_screen, 0, 0);
	for (strp = helpstr; strp->h_desc != TXT_NONE; strp++)
	    if (strp->h_ch == helpch)
	    {
		lower_msg = TRUE;
		msg("%s  %s", unctrl(strp->h_ch), lang_text(strp->h_desc));
		lower_msg = FALSE;
		return;
	    }
	msg(lang_text(TXT_HELP_UNKNOWN_KEY), unctrl(helpch));
	return;
    }
    /*
     * Here we print help for everything.
     * Then wait before we return to command mode
     */
    numprint = 0;
    for (strp = helpstr; strp->h_desc != TXT_NONE; strp++)
	if (strp->h_print)
	    numprint++;
    if (numprint & 01)		/* round odd numbers up */
	numprint++;
    numprint /= 2;
    if (numprint > NUMLINES - 1)
	numprint = NUMLINES - 1;

    clear_menu_window();
    cnt = 0;
    for (strp = helpstr; strp->h_desc != TXT_NONE; strp++) {
        if (!strp->h_print)
            continue;
        if (cnt == numprint * 2) {
            write_menu_text(NUMLINES - 1, 0, NUMCOLS, lang_text(TXT_HINT_NEXT_PAGE));
            refresh_game_window(hw);
            wait_for(' ');
            clear_menu_window();
            cnt = 0;
        }
        int column = cnt >= numprint ? NUMCOLS / 2 : 0;
        snprintf(prbuf, MAXSTR, "%-4s%s", strp->h_ch ? unctrl(strp->h_ch) : "", lang_text(strp->h_desc));
        write_menu_text(cnt % numprint, column, column + NUMCOLS / 2 - 1, prbuf);
        ++cnt;
    }
    write_menu_text(NUMLINES - 1, 0, NUMCOLS, lang_text(TXT_HINT_RETURN_SPACE));
    refresh_game_window(hw);
    wait_for(' ');
    clearok(game_screen, TRUE);
    msg("");
    touchwin(game_screen);
    refresh_game_window(game_screen);
}

/*
 * identify:
 *	Tell the player what a certain thing is.
 */
void
identify()
{
    register int ch;
    const struct localized_help *hp;
    const char *str;
    static const struct localized_help ident_list[] = {
	{'|',		TXT_SYMBOL_WALL,		FALSE},
	{'-',		TXT_SYMBOL_WALL,		FALSE},
	{GOLD,		TXT_SYMBOL_GOLD,				FALSE},
	{STAIRS,	TXT_SYMBOL_STAIRS,			FALSE},
	{DOOR,		TXT_SYMBOL_DOOR,				FALSE},
	{FLOOR,		TXT_SYMBOL_FLOOR,			FALSE},
	{PLAYER,	TXT_PLAYER,				FALSE},
	{PASSAGE,	TXT_SYMBOL_PASSAGE,			FALSE},
	{TRAP,		TXT_SYMBOL_TRAP,				FALSE},
	{POTION,	TXT_ITEM_POTION,			FALSE},
	{SCROLL,	TXT_ITEM_SCROLL,			FALSE},
	{FOOD,		TXT_ITEM_FOOD,				FALSE},
	{WEAPON,	TXT_ITEM_WEAPON,			FALSE},
	{' ',		TXT_SYMBOL_ROCK,			FALSE},
	{ARMOR,		TXT_ITEM_ARMOR,			FALSE},
	{AMULET,	TXT_ITEM_AMULET,		FALSE},
	{RING,		TXT_ITEM_RING,				FALSE},
	{STICK,		TXT_ITEM_WAND_OR_STAFF,		FALSE},
	{'\0'}
    };

    msg(lang_text(TXT_IDENTIFY_SYMBOL_PROMPT));
    ch = readchar();
    mpos = 0;
    if (ch == ESCAPE)
    {
	msg("");
	return;
    }
    if (isupper(ch))
	str = monster_name(ch);
    else
    {
	str = lang_text(TXT_IDENTIFY_UNKNOWN_SYMBOL);
	for (hp = ident_list; hp->h_ch != '\0'; hp++)
	    if (hp->h_ch == ch)
	    {
		str = lang_text(hp->h_desc);
		break;
	    }
    }
    msg("'%s': %s", unctrl(ch), str);
}

/*
 * d_level:
 *	He wants to go down a level
 */
void
d_level()
{
    if (levit_check())
	return;
    if (ground_symbol_at(hero.y, hero.x) != STAIRS)
	msg(lang_text(TXT_NO_STAIRS_DOWN));
    else
    {
	level++;
	seenstairs = FALSE;
	new_level();
	mark_save_changed();
	maybe_auto_save();
    }
}

/*
 * u_level:
 *	He wants to go up a level
 */
void
u_level()
{
    if (levit_check())
	return;
    if (ground_symbol_at(hero.y, hero.x) == STAIRS)
	if (amulet)
	{
	    level--;
	    if (level == 0)
		total_winner();
	    new_level();
	    msg(lang_text(TXT_STAIRS_SICK));
	    mark_save_changed();
	    maybe_auto_save();
	}
	else
	    msg(lang_text(TXT_WAY_MAGIC_BLOCKED));
    else
	msg(lang_text(TXT_NO_STAIRS_UP));
}

/*
 * levit_check:
 *	Check to see if she's levitating, and if she is, print an
 *	appropriate message.
 */
bool
levit_check()
{
    if (!on(player, ISLEVIT))
	return FALSE;
    msg(lang_text(TXT_LEVITATION_BLOCKED));
    return TRUE;
}

static struct obj_info *item_name_info(const THING *item, const char **default_name)
{
    int kind = item->o_which;
    switch (item->o_type) {
    case RING:
        *default_name = r_stones[kind];
        return &ring_info[kind];
    case POTION:
        *default_name = p_colors[kind];
        return &pot_info[kind];
    case SCROLL:
        *default_name = s_names[kind];
        return &scr_info[kind];
    case STICK:
        *default_name = ws_made[kind];
        return &ws_info[kind];
    default:
        *default_name = NULL;
        return NULL;
    }
}

bool can_name_item(const THING *item)
{
    const char *default_name;
    const struct obj_info *info = item_name_info(item, &default_name);
    return item->o_type != FOOD && (!info || !info->oi_know);
}

void
call(THING *selected_item)
{
    THING *obj = selected_item ? selected_item : get_item(lang_text(TXT_ITEM_ACTION_NAME), CALLABLE);
    if (obj == NULL)
	return;
    if (obj->o_type == FOOD) {
	msg(lang_text(TXT_CALL_INVALID));
	return;
    }
    const char *elsewise;
    struct obj_info *info = item_name_info(obj, &elsewise);
    char **guess = info ? &info->oi_guess : &obj->o_label;
    char localized_title[MAXSTR];
    if (obj->o_type == SCROLL)
        elsewise = scroll_title(obj->o_which, localized_title);
    if (*guess)
	elsewise = *guess;
    if (info && info->oi_know)
    {
	msg(lang_text(TXT_CALL_IDENTIFIED));
	return;
    }
    if (elsewise != NULL && elsewise == *guess)
	msg(lang_text(TXT_CALL_PREVIOUS), elsewise);
    msg(lang_text(TXT_NAME_PROMPT));

    if (elsewise == NULL)
	strcpy(prbuf, "");
    else
	strcpy(prbuf, elsewise);
    bool accepted = get_str(prbuf, game_screen) == NORM;
    if (accepted && (!*guess || strcmp(*guess, prbuf) != 0))
    {
        char *label = malloc(strlen(prbuf) + 1);
        if (label == NULL)
            return;
        strcpy(label, prbuf);
        if (info == NULL) {
            label = keep_item_label(label);
            if (label == NULL)
                return;
        } else {
            free(*guess);
        }
        *guess = label;
        mark_save_changed();
    }
}

/*
 * current:
 *	Print the current weapon/armor
 */
void
current(THING *item, RogueText slot)
{
    after = FALSE;
    if (!item) {
        msg(lang_text(TXT_EQUIPMENT_EMPTY), lang_text(slot));
        return;
    }

    char name[MAXSTR];
    format_inventory_name(item, name, sizeof name, FALSE);
    msg(lang_text(TXT_EQUIPMENT_SLOT), lang_text(slot), item->o_packch, name);
}
