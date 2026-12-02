/*
 * Contains functions for dealing with things like potions, scrolls,
 * and other items.
 *
 * @(#)things.c	4.53 (Berkeley) 02/05/99
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#include <curses.h>
#include <string.h>
#include <ctype.h>
#include "core/rogue.h"
#include "game/ui/status_panel.h"

static void format_identified_item(char *text, size_t capacity, THING *obj, const char *type,
                                   const char *which, const struct obj_info *info,
                                   char *(*describe)(THING *))
{
    if (info->oi_know)
        snprintf(text, capacity, "%s %s%s (%s)", lang_text(info->oi_name), type, describe(obj), which);
    else if (info->oi_guess)
        snprintf(text, capacity, "'%s' %s%s (%s)", info->oi_guess, type, describe(obj), which);
    else
        snprintf(text, capacity, "%s %s", which, type);
}

char *
inv_name(THING *obj, bool drop)
{
    NOOP(drop);
    format_inventory_name(obj, prbuf, MAXSTR, TRUE);
    return prbuf;
}

void
format_inventory_name(THING *obj, char *text, size_t capacity, bool describe_equipment)
{
    if (!capacity)
        return;
    int which = obj->o_which;
    bool known = (obj->o_flags & ISKNOW) != 0;
    const char *condition = "";

    switch (obj->o_type) {
    case POTION:
        format_identified_item(text, capacity, obj, lang_text(TXT_ITEM_POTION), lang_material(p_colors[which]), &pot_info[which], nullstr);
        break;
    case RING:
        format_identified_item(text, capacity, obj, lang_text(TXT_ITEM_RING), lang_material(r_stones[which]), &ring_info[which], ring_num);
        break;
    case STICK:
        format_identified_item(text, capacity, obj, strcmp(ws_type[which], "staff") == 0 ? lang_text(TXT_ITEM_STAFF) : lang_text(TXT_ITEM_WAND),
                               lang_material(ws_made[which]), &ws_info[which], charge_str);
        break;
    case SCROLL: {
        const struct obj_info *info = &scr_info[which];
        if (info->oi_know)
            snprintf(text, capacity, lang_text(TXT_ITEM_SCROLL_KNOWN), lang_text(info->oi_name));
        else if (info->oi_guess)
            snprintf(text, capacity, lang_text(TXT_ITEM_SCROLL_GUESSED), info->oi_guess);
        else {
            char localized[MAXSTR];
            snprintf(text, capacity, lang_text(TXT_ITEM_SCROLL_UNKNOWN), scroll_title(which, localized));
        }
        break;
    }
    case FOOD:
        snprintf(text, capacity, "%s", which == 1 ? lang_material(fruit) : lang_text(TXT_ITEM_FOOD));
        break;
    case WEAPON:
        if (known)
            snprintf(text, capacity, "%s [%+d,%+d]", lang_text(weap_info[which].oi_name), obj->o_hplus, obj->o_dplus);
        else
            snprintf(text, capacity, "%s", lang_text(weap_info[which].oi_name));
        break;
    case ARMOR:
        if (known)
            snprintf(text, capacity, lang_text(TXT_ITEM_ARMOR_BONUS), lang_text(arm_info[which].oi_name),
                     a_class[which] - obj->o_arm, 10 - obj->o_arm);
        else
            snprintf(text, capacity, "%s", lang_text(arm_info[which].oi_name));
        break;
    case AMULET:
        snprintf(text, capacity, lang_text(TXT_ITEM_AMULET));
        break;
    case GOLD:
        snprintf(text, capacity, lang_text(TXT_ITEM_GOLD_COUNT), obj->o_goldval);
        return;
    default:
        snprintf(text, capacity, lang_text(TXT_ITEM_UNKNOWN));
        break;
    }
    size_t size = strlen(text);
    if (obj->o_count > 1)
        snprintf(text + size, capacity - size, lang_text(TXT_ITEM_QUANTITY), obj->o_count);
    if (obj->o_label && (obj->o_type == ARMOR || obj->o_type == WEAPON)) {
        size = strlen(text);
        snprintf(text + size, capacity - size, " '%s'", obj->o_label);
    }
    if (describe_equipment && inv_describe) {
        if (obj == cur_armor || obj == cur_weapon)
            condition = lang_text(TXT_ITEM_EQUIPPED);
        else if (obj == cur_ring[LEFT])
            condition = lang_text(TXT_ITEM_LEFT_HAND);
        else if (obj == cur_ring[RIGHT])
            condition = lang_text(TXT_ITEM_RIGHT_HAND);
    }
    size = strlen(text);
    snprintf(text + size, capacity - size, "%s", condition);
}

/*
 * drop:
 *	Put something down
 */

void
drop(THING *selected_item)
{
    char ch;
    THING *obj;

    ch = ground_symbol_at(hero.y, hero.x);
    if (ch != FLOOR && ch != PASSAGE)
    {
	after = FALSE;
	msg(lang_text(TXT_DROP_SPACE_OCCUPIED));
	return;
    }
    obj = selected_item ? selected_item : get_item(lang_text(TXT_ITEM_ACTION_DROP), 0);
    if (obj == NULL || !dropcheck(obj)) {
	if (selected_item)
	    after = FALSE;
	return;
    }
    obj = leave_pack(obj, TRUE, (bool)!ISMULT(obj->o_type));
    /*
     * Link it into the level object list
     */
    attach(lvl_obj, obj);
    mark_terrain(hero.y, hero.x, F_DROPPED);
    obj->o_pos = hero;
    if (obj->o_type == AMULET)
	amulet = FALSE;
    msg(lang_text(TXT_ITEM_DROPPED), inv_name(obj, TRUE));
}

/*
 * dropcheck:
 *	Do special checks for dropping or unweilding|unwearing|unringing
 */
bool
dropcheck(THING *obj)
{
    if (obj == NULL)
	return TRUE;
    if (obj != cur_armor && obj != cur_weapon
	&& obj != cur_ring[LEFT] && obj != cur_ring[RIGHT])
	    return TRUE;
    if (obj->o_flags & ISCURSED)
    {
	msg(lang_text(TXT_ITEM_CURSED));
	return FALSE;
    }
    if (obj == cur_weapon)
	cur_weapon = NULL;
    else if (obj == cur_armor)
    {
	waste_time();
	cur_armor = NULL;
    }
    else
    {
	cur_ring[obj == cur_ring[LEFT] ? LEFT : RIGHT] = NULL;
	switch (obj->o_which)
	{
	    case R_ADDSTR:
		chg_str(-obj->o_arm);
		break;
	    case R_SEEINVIS:
		unsee();
		extinguish(unsee);
		break;
	}
    }
    return TRUE;
}

/*
 * new_thing:
 *	Return a new thing
 */
THING *
new_thing()
{
    THING *cur;
    int r;

    cur = new_item();
    cur->o_hplus = 0;
    cur->o_dplus = 0;
    strncpy(cur->o_damage, "0x0", sizeof(cur->o_damage));
    strncpy(cur->o_hurldmg, "0x0", sizeof(cur->o_hurldmg));
    cur->o_arm = 11;
    cur->o_count = 1;
    cur->o_group = 0;
    cur->o_flags = 0;
    /*
     * Decide what kind of object it will be
     * If we haven't had food for a while, let it be food.
     */
    switch (no_food > 3 ? 2 : pick_one(things, NUMTHINGS))
    {
	case 0:
	    cur->o_type = POTION;
	    cur->o_which = pick_one(pot_info, MAXPOTIONS);
	when 1:
	    cur->o_type = SCROLL;
	    cur->o_which = pick_one(scr_info, MAXSCROLLS);
	when 2:
	    cur->o_type = FOOD;
	    no_food = 0;
	    if (rnd(10) != 0)
		cur->o_which = 0;
	    else
		cur->o_which = 1;
	when 3:
	    init_weapon(cur, pick_one(weap_info, MAXWEAPONS));
	    if ((r = rnd(100)) < 10)
	    {
		cur->o_flags |= ISCURSED;
		cur->o_hplus -= rnd(3) + 1;
	    }
	    else if (r < 15)
		cur->o_hplus += rnd(3) + 1;
	when 4:
	    cur->o_type = ARMOR;
	    cur->o_which = pick_one(arm_info, MAXARMORS);
	    cur->o_arm = a_class[cur->o_which];
	    if ((r = rnd(100)) < 20)
	    {
		cur->o_flags |= ISCURSED;
		cur->o_arm += rnd(3) + 1;
	    }
	    else if (r < 28)
		cur->o_arm -= rnd(3) + 1;
	when 5:
	    cur->o_type = RING;
	    cur->o_which = pick_one(ring_info, MAXRINGS);
	    switch (cur->o_which)
	    {
		case R_ADDSTR:
		case R_PROTECT:
		case R_ADDHIT:
		case R_ADDDAM:
		    if ((cur->o_arm = rnd(3)) == 0)
		    {
			cur->o_arm = -1;
			cur->o_flags |= ISCURSED;
		    }
		when R_AGGR:
		case R_TELEPORT:
		    cur->o_flags |= ISCURSED;
	    }
	when 6:
	    cur->o_type = STICK;
	    cur->o_which = pick_one(ws_info, MAXSTICKS);
	    fix_stick(cur);
#ifdef MASTER
	otherwise:
	    debug("Picked a bad kind of object");
	    wait_for(' ');
#endif
    }
    return cur;
}

/*
 * pick_one:
 *	Pick an item out of a list of nitems possible objects
 */
int
pick_one(struct obj_info *info, int nitems)
{
    struct obj_info *end;
    struct obj_info *start;
    int i;

    start = info;
    for (end = &info[nitems], i = rnd(100); info < end; info++)
	if (i < info->oi_prob)
	    break;
    if (info == end)
    {
#ifdef MASTER
	if (wizard)
	{
	    msg(lang_text(TXT_INVALID_PICK), i, nitems);
	    for (info = start; info < end; info++)
		msg("%s: %d%%", lang_text(info->oi_name), info->oi_prob);
	}
#endif
	info = start;
    }
    return (int)(info - start);
}

/*
 * discovered:
 *	list what the player has discovered in this game of a certain type
 */
static int line_cnt = 0;

static bool newpage = FALSE;

static const char *lastfmt, *lastarg;


void
discovered()
{
    char ch;
    bool disc_list;

    do {
	disc_list = FALSE;
	msg(lang_text(TXT_DISCOVERY_PROMPT));
	ch = readchar();
	switch (ch)
	{
	    case ESCAPE:
		msg("");
		return;
	    case POTION:
	    case SCROLL:
	    case RING:
	    case STICK:
	    case '*':
		disc_list = TRUE;
		break;
	    default:
		if (terse)
		    msg(lang_text(TXT_DISCOVERY_INVALID));
		else
		    msg(lang_text(TXT_DISCOVERY_KEYS), POTION, SCROLL, RING, STICK);
	}
    } while (!disc_list);
    if (ch == '*')
    {
	print_disc(POTION);
	add_line("", NULL);
	print_disc(SCROLL);
	add_line("", NULL);
	print_disc(RING);
	add_line("", NULL);
	print_disc(STICK);
	end_line();
    }
    else
    {
	print_disc(ch);
	end_line();
    }
}

/*
 * print_disc:
 *	Print what we've discovered of type 'type'
 */

#define MAX4(a,b,c,d)	(a > b ? (a > c ? (a > d ? a : d) : (c > d ? c : d)) : (b > c ? (b > d ? b : d) : (c > d ? c : d)))


static const struct discovery_group {
    char type;
    struct obj_info *items;
    int count;
} discovery_groups[] = {
    {POTION, pot_info, MAXPOTIONS}, {SCROLL, scr_info, MAXSCROLLS},
    {RING, ring_info, MAXRINGS}, {STICK, ws_info, MAXSTICKS}
};

static bool is_discovered(const struct obj_info *info)
{
    return info->oi_know || info->oi_guess != NULL;
}

static void format_discovery(char type, int id, char *text, size_t size)
{
    THING item = {0};
    item.o_type = type;
    item.o_count = 1;
    item.o_which = id;
    format_inventory_name(&item, text, size, FALSE);
}

int discovery_entry(int row, char *text, size_t size)
{
    int count = 0;
    for (size_t group = 0; group < sizeof discovery_groups / sizeof *discovery_groups; ++group) {
        const struct discovery_group *entries = &discovery_groups[group];
        for (int i = 0; i < entries->count; ++i) {
            if (!is_discovered(&entries->items[i]))
                continue;
            if (count++ == row && text) {
                format_discovery(entries->type, i, text, size);
                return count;
            }
        }
    }
    return count;
}

void
print_disc(char type)
{
    const struct discovery_group *entries = NULL;
    for (size_t group = 0; group < sizeof discovery_groups / sizeof *discovery_groups; ++group)
        if (discovery_groups[group].type == type)
            entries = &discovery_groups[group];
    if (!entries)
        return;

    int order[MAX4(MAXSCROLLS, MAXPOTIONS, MAXRINGS, MAXSTICKS)];
    set_order(order, entries->count);
    int found = 0;
    for (int i = 0; i < entries->count; ++i) {
        int id = order[i];
        if (is_discovered(&entries->items[id])) {
            format_discovery(type, id, prbuf, MAXSTR);
            add_line("%s", prbuf);
            ++found;
        }
    }
    if (!found)
        add_line(nothing(type), NULL);
}

/*
 * set_order:
 *	Set up order for list
 */

void
set_order(int *order, int numthings)
{
    int i, r, t;

    for (i = 0; i< numthings; i++)
	order[i] = i;

    for (i = numthings; i > 0; i--)
    {
	r = rnd(i);
	t = order[i - 1];
	order[i - 1] = order[r];
	order[r] = t;
    }
}

/*
 * add_line:
 *	Add a line to the list of discoveries
 */
/* VARARGS1 */
void
add_line(const char *fmt, const char *arg)
{
    WINDOW *tw;
    static int maxlen;
    const char *prompt = lang_text(TXT_HINT_CONTINUE_SPACE);

    if (line_cnt == 0)
    {
	    clear_menu_window();
	    if (inv_type == INV_SLOW)
		mpos = 0;
    }
    if (inv_type == INV_SLOW)
    {
	if (fmt && *fmt != '\0')
	    msg(fmt, arg);
	line_cnt++;
    }
    else
    {
	if (line_cnt >= NUMLINES - 1 || fmt == NULL)
	{
	    if (inv_type == INV_OVER && fmt == NULL && !newpage && line_cnt < DUNGEON_ROWS)
	    {
		msg("");
		refresh_game_window(game_screen);
		int prompt_width = write_menu_text(line_cnt, 0, NUMCOLS - 2, prompt);
		int content_width = maxlen > prompt_width ? maxlen : prompt_width;
		int width = content_width + 2;
		tw = newpad(line_cnt + 1, width);
		if (!tw)
		    fatal(lang_text(TXT_INVENTORY_ALLOCATION_ERROR));
		copywin(hw, tw, 0, 0, 0, 1, line_cnt, width - 1, FALSE);
		refresh_inventory_overlay(tw);
		wait_for(' ');
		delwin(tw);
		refresh_game_window(game_screen);
		touchwin(game_screen);
	    }
	    else
	    {
		write_menu_text(NUMLINES - 1, 0, NUMCOLS, prompt);
		refresh_game_window(hw);
		wait_for(' ');
		clearok(curscr, TRUE);
		clear_menu_window();
		touchwin(game_screen);
	    }
	    newpage = TRUE;
	    line_cnt = 0;
	    maxlen = 0;
	}
	if (fmt != NULL && !(line_cnt == 0 && *fmt == '\0'))
	{
	    char line[MAXSTR];
	    snprintf(line, sizeof line, fmt, arg);
	    int columns = write_menu_text(line_cnt++, 0, NUMCOLS - 2, line);
	    if (maxlen < columns)
		maxlen = columns;
	    lastfmt = fmt;
	    lastarg = arg;
	}
    }
}

/*
 * end_line:
 *	End the list of lines
 */

void
end_line()
{
    if (inv_type != INV_SLOW)
    {
	if (line_cnt == 1 && !newpage)
	{
	    mpos = 0;
	    msg(lastfmt, lastarg);
	}
	else
	    add_line((char *) NULL, NULL);
    }
    line_cnt = 0;
    newpage = FALSE;
}

/*
 * nothing:
 *	Set up prbuf so that message for "nothing found" is there
 */
char *
nothing(char type)
{
    if (type == '*')
        snprintf(prbuf, MAXSTR, "%s", lang_text(TXT_DISCOVERY_NONE));
    else
        snprintf(prbuf, MAXSTR, lang_text(TXT_DISCOVERY_NONE_TYPE), type_name(type));
    return prbuf;
}

/*
 * nullstr:
 *	Return a pointer to a null-length string
 */
char *
nullstr(THING *ignored)
{
    NOOP(ignored);
    return "";
}

# ifdef	MASTER
/*
 * pr_list:
 *	List possible potions, scrolls, etc. for wizard.
 */

void
pr_list()
{
    int ch;

    msg(lang_text(TXT_WIZARD_ITEM_TYPE));
    ch = readchar();
    switch (ch)
    {
	case POTION:
	    pr_spec(pot_info, MAXPOTIONS);
	when SCROLL:
	    pr_spec(scr_info, MAXSCROLLS);
	when RING:
	    pr_spec(ring_info, MAXRINGS);
	when STICK:
	    pr_spec(ws_info, MAXSTICKS);
	when ARMOR:
	    pr_spec(arm_info, MAXARMORS);
	when WEAPON:
	    pr_spec(weap_info, MAXWEAPONS);
	otherwise:
	    return;
    }
}

/*
 * pr_spec:
 *	Print specific list of possible items to choose from
 */

void
pr_spec(struct obj_info *info, int nitems)
{
    struct obj_info *endp;
    int i, lastprob;

    endp = &info[nitems];
    lastprob = 0;
    for (i = '0'; info < endp; i++)
    {
	if (i == '9' + 1)
	    i = 'a';
	sprintf(prbuf, "%c: %%s (%d%%%%)", i, info->oi_prob - lastprob);
	lastprob = info->oi_prob;
	add_line(prbuf, lang_text(info->oi_name));
	info++;
    }
    end_line();
}
# endif	/* MASTER */
