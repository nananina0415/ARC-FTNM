/*
 * This file has all the code for the option command.  I would rather
 * this command were not necessary, but it is the only way to keep the
 * wolves off of my back.
 *
 * @(#)options.c	4.24 (Berkeley) 05/10/83
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#include <stdlib.h>
#include <curses.h>
#include <ctype.h>
#include <string.h>
#include "core/rogue.h"
#include "game/ui/status_panel.h"

#define	EQSTR(a, b, c)	(strncmp(a, b, c) == 0)

#define NUM_OPTIONS (sizeof optlist / sizeof *optlist)
#define NUM_OPTS (NUM_OPTIONS - 1)

/*
 * description of an option and what to do with it
 */
struct optstruct {
    char	*o_name;	/* option name */
    RogueText	o_prompt;	/* prompt for interactive entry */
    void 	*o_opt;		/* pointer to thing to set */
				/* function to print value */
    void 	(*o_putfunc)(void *opt);
				/* function to get value interactively */
    int		(*o_getfunc)(void *opt, WINDOW *win);
};

typedef struct optstruct	OPTION;

void	pr_optname(OPTION *op);
static void put_language(void *value);
static int get_language(void *value, WINDOW *win);
static RogueLanguage selected_language;

OPTION	optlist[] = {
    {"language", TXT_OPT_LANGUAGE, &selected_language, put_language, get_language},
    {"terse",	 TXT_OPT_TERSE,
		 &terse,	put_bool,	get_bool	},
    {"flush",	 TXT_OPT_FLUSH,
		 &fight_flush,	put_bool,	get_bool	},
    {"jump",	 TXT_OPT_JUMP,
		 &jump,		put_bool,	get_bool	},
    {"seefloor", TXT_OPT_SEE_FLOOR,
		 &see_floor,	put_bool,	get_sf		},
    {"passgo",	TXT_OPT_PASS_GO,
		 &passgo,	put_bool,	get_bool	},
    {"tombstone", TXT_OPT_TOMBSTONE,
		 &tombstone,	put_bool,	get_bool	},
    {"inven",	TXT_OPT_INVENTORY,
		 &inv_type,	put_inv_t,	get_inv_t	},
    {"name",	 TXT_OPT_NAME,
		 whoami,	put_str,	get_str		},
    {"fruit",	 TXT_OPT_FRUIT,
		 fruit,		put_str,	get_str		},
    /* 기존 환경 옵션으로 지정한 저장 파일은 불러오기에서 찾을 수 있다. */
    {"file",	 TXT_OPT_SAVE_FILE,
		 file_name,	put_str,	get_str		}
};

static const RogueText inventory_labels[] = {
        [INV_OVER] = TXT_OPT_OVERLAY, [INV_SLOW] = TXT_OPT_MESSAGES, [INV_CLEAR] = TXT_OPT_FULLSCREEN
    };
int panel_option_summary(int index, char *text, size_t size)
{
    if (index < 0 || (size_t)index >= NUM_OPTS)
        return FALSE;
    const OPTION *op = &optlist[index];
    const char *value = op->o_opt;
    if (op->o_putfunc == put_bool)
        value = *(bool *)op->o_opt ? lang_text(TXT_OPT_ENABLED) : lang_text(TXT_OPT_DISABLED);
    else if (op->o_putfunc == put_inv_t)
        value = lang_text(inventory_labels[*(int *)op->o_opt]);
    else if (op->o_putfunc == put_language)
        value = lang_text(lang_current() == LANG_KO ? TXT_LANGUAGE_KOREAN : TXT_LANGUAGE_ENGLISH);
    snprintf(text, size, "%s: %s", lang_text(op->o_prompt), value);
    return TRUE;
}

/*
 * option:
 *	Print and then set options from the terminal
 */

void
option(void)
{
    option_at(0);
}

void
option_at(int start_row)
{
    OPTION	*op;

    selected_language = lang_current();
    clear_menu_window();
    /*
     * Display current values of options
     */
    for (op = optlist; op <= &optlist[NUM_OPTS-1]; op++)
    {
	pr_optname(op);
	(*op->o_putfunc)(op->o_opt);
	waddch(hw, '\n');
    }
    /*
     * Set values
     */
    for (int row = start_row; row < (int)NUM_OPTS;)
    {
	op = &optlist[row];
	wmove(hw, row, 0);
	pr_optname(op);
	int result = (*op->o_getfunc)(op->o_opt, hw);
	if (result == QUIT)
	    break;
	if (result != MINUS)
	    ++row;
	else if (row > 0)
	    --row;
	else
	    putchar('\007');
    }
    /*
     * Switch back to original screen
     */
    write_menu_text(NUMLINES - 1, 0, NUMCOLS, lang_text(TXT_HINT_RETURN_SPACE));
    refresh_game_window(hw);
    wait_for(' ');
    clearok(curscr, TRUE);
    touchwin(game_screen);
    after = FALSE;
    if (selected_language != lang_current() && !lang_set(selected_language))
        msg(lang_text(TXT_LANGUAGE_SAVE_FAILED));
}

/*
 * pr_optname:
 *	Print out the option name prompt
 */

void
pr_optname(OPTION *op)
{
    int row = getcury(hw);
    snprintf(prbuf, MAXSTR, "%s (%s): ", lang_text(op->o_prompt), op->o_name);
    write_menu_text(row, 0, NUMCOLS, prbuf);
}

/*
 * put_bool
 *	Put out a boolean
 */

static void option_value(const char *text)
{
    int row, column;
    getyx(hw, row, column);
    clear_menu_text_from(row, column);
    write_menu_text(row, column, NUMCOLS, text);
}

void
put_bool(void *value)
{
    option_value(lang_text(*(bool *)value ? TXT_OPT_ENABLED : TXT_OPT_DISABLED));
}

static void put_language(void *value)
{
    waddstr(hw, lang_code(*(RogueLanguage *)value));
}

static int get_language(void *value, WINDOW *win)
{
    int row, column;
    getyx(win, row, column);
    for (;;) {
        wmove(win, row, column);
        waddstr(win, lang_code(*(RogueLanguage *)value));
        waddstr(win, "  [K] ko / [E] en");
        refresh_game_window(win);
        int key = readchar();
        switch (key) {
        case 'k': case 'K': *(RogueLanguage *)value = LANG_KO; break;
        case 'e': case 'E': *(RogueLanguage *)value = LANG_EN; break;
        case '\n': case '\r': break;
        case ESCAPE: return QUIT;
        case '-': return MINUS;
        default: continue;
        }
        wmove(win, row, column);
        wclrtoeol(win);
        put_language(value);
        waddch(win, '\n');
        return NORM;
    }
}

/*
 * put_str:
 *	Put out a string
 */

void
put_str(void *str)
{
    waddstr(hw, (char *) str);
}

/*
 * put_inv_t:
 *	Put out an inventory type
 */

void
put_inv_t(void *ip)
{
    option_value(lang_text(inventory_labels[*(int *)ip]));
}

/*
 * get_bool:
 *	Allow changing a boolean option and print it out
 */
int
get_bool(void *value, WINDOW *win)
{
    bool *enabled = value;
    int row, column;
    getyx(win, row, column);
    for (;;) {
        char text[MAXSTR];
        snprintf(text, sizeof text, "%s  %s", lang_text(*enabled ? TXT_OPT_ENABLED : TXT_OPT_DISABLED),
                 lang_text(TXT_OPT_BOOL_KEYS));
        wmove(win, row, column);
        option_value(text);
        refresh_game_window(win);
        switch (readchar()) {
        case 't': case 'T': *enabled = TRUE; break;
        case 'f': case 'F': *enabled = FALSE; break;
        case '\n': case '\r': break;
        case ESCAPE: wmove(win, row, column); put_bool(value); return QUIT;
        case '-': wmove(win, row, column); put_bool(value); return MINUS;
        default: continue;
        }
        wmove(win, row, column);
        put_bool(value);
        return NORM;
    }
}

/*
 * get_sf:
 *	Change value and handle transition problems from see_floor to
 *	!see_floor.
 */
int
get_sf(void *vp, WINDOW *win)
{
    bool	*bp = (bool *) vp;
    bool	was_sf;
    int		retval;

    was_sf = see_floor;
    retval = get_bool(bp, win);
    if (retval != NORM) return retval;
    if (was_sf != see_floor)
    {
	if (!see_floor) {
	    see_floor = TRUE;
	    erase_lamp(&hero, proom);
	    see_floor = FALSE;
	}
	else
	    look(FALSE);
    }
    return(NORM);
}

/*
 * get_str:
 *	Set a string option
 */
#define MAXINP	50	/* max string to read from terminal or environment */

int
get_str(void *vopt, WINDOW *win)
{
    char *opt = (char *) vopt;
    char *sp;
    int oy, ox;
    int i;
    signed char c;
    static char buf[MAXSTR];

    getyx(win, oy, ox);
    refresh_game_window(win);
    /*
     * loop reading in the string, and put it in a temporary buffer
     */
    for (sp = buf; (c = readchar()) != '\n' && c != '\r' && c != ESCAPE;
	wclrtoeol(win), refresh_game_window(win))
    {
	if (c == -1)
	    continue;
	else if (c == '\b' || c == 127 || c == erasechar())	/* process erase character */
	{
	    if (sp > buf)
	    {
		sp--;
		for (i = (int) strlen(unctrl(*sp)); i; i--)
		    waddch(win, '\b');
	    }
	    continue;
	}
	else if (c == killchar())	/* process kill character */
	{
	    sp = buf;
	    wmove(win, oy, ox);
	    continue;
	}
	else if (sp == buf)
	{
	    if (c == '-' && win != game_screen)
		break;
	    else if (c == '~')
	    {
		strcpy(buf, home);
		waddstr(win, home);
		sp += strlen(home);
		continue;
	    }
	}
	if (sp >= &buf[MAXINP] || !(isprint(c) || c == ' '))
	    putchar(CTRL('G'));
	else
	{
	    *sp++ = c;
	    waddstr(win, unctrl(c));
	}
    }
    *sp = '\0';
    if (sp > buf)	/* only change option if something has been typed */
	strucpy(opt, buf, (int) strlen(buf));
    mvwprintw(win, oy, ox, "%s\n", opt);
    refresh_game_window(win);
    if (win == game_screen)
	mpos += (int)(sp - buf);
    if (c == '-')
	return MINUS;
    else if (c == ESCAPE)
	return QUIT;
    else
	return NORM;
}

/*
 * get_inv_t
 *	Get an inventory type name
 */
int
get_inv_t(void *value, WINDOW *win)
{
    int *inventory = value;
    int row, column;
    getyx(win, row, column);
    for (;;) {
        char text[MAXSTR];
        snprintf(text, sizeof text, "%s  %s", lang_text(inventory_labels[*inventory]),
                 lang_text(TXT_OPT_INVENTORY_KEYS));
        wmove(win, row, column);
        option_value(text);
        refresh_game_window(win);
        switch (readchar()) {
        case 'o': case 'O': *inventory = INV_OVER; break;
        case 's': case 'S': *inventory = INV_SLOW; break;
        case 'c': case 'C': *inventory = INV_CLEAR; break;
        case '\n': case '\r': break;
        case ESCAPE: wmove(win, row, column); put_inv_t(value); return QUIT;
        case '-': wmove(win, row, column); put_inv_t(value); return MINUS;
        default: continue;
        }
        wmove(win, row, column);
        put_inv_t(value);
        return NORM;
    }
}

#ifdef MASTER
/*
 * get_num:
 *	Get a numeric option
 */
int
get_num(void *vp, WINDOW *win)
{
    short *opt = (short *) vp;
    int i;
    static char buf[MAXSTR];

    if ((i = get_str(buf, win)) == NORM)
	*opt = (short) atoi(buf);
    return i;
}
#endif

/*
 * parse_opts:
 *	Parse options from string, usually taken from the environment.
 *	The string is a series of comma seperated values, with booleans
 *	being stated as "name" (true) or "noname" (false), and strings
 *	being "name=....", with the string being defined up to a comma
 *	or the end of the entire option string.
 */

void
parse_opts(char *str)
{
    char *sp;
    OPTION *op;
    int len;
    char **i;
    char *start;

    while (*str)
    {
	/*
	 * Get option name
	 */
	for (sp = str; isalpha(*sp); sp++)
	    continue;
	len = (int)(sp - str);
	/*
	 * Look it up and deal with it
	 */
	for (op = optlist; op < optlist + NUM_OPTIONS; op++)
	    if (EQSTR(str, op->o_name, len))
	    {
		if (op->o_putfunc == put_language)
		{
		    while (*sp && *sp != ',')
			sp++;
		    break;
		}
		if (op->o_putfunc == put_bool)	/* if option is a boolean */
		    *(bool *)op->o_opt = TRUE;	/* NOSTRICT */
		else				/* string option */
		{
		    /*
		     * Skip to start of string value
		     */
		    for (str = sp + 1; *str == '='; str++)
			continue;
		    if (*str == '~')
		    {
			strcpy((char *) op->o_opt, home);	  /* NOSTRICT */
			start = (char *) op->o_opt + strlen(home);/* NOSTRICT */
			while (*++str == '/')
			    continue;
		    }
		    else
			start = (char *) op->o_opt;	/* NOSTRICT */
		    /*
		     * Skip to end of string value
		     */
		    for (sp = str + 1; *sp && *sp != ','; sp++)
			continue;
		    /*
		     * check for type of inventory
		     */
		    if (op->o_putfunc == put_inv_t)
		    {
			if (islower(*str))
			    *str = (char) toupper(*str);
			for (i = inv_t_name; i <= &inv_t_name[INV_CLEAR]; i++)
			    if (strncmp(str, *i, sp - str) == 0)
			    {
				inv_type = (int)(i - inv_t_name);
				break;
			    }
		    }
		    else
			strucpy(start, str, (int)(sp - str));
		}
		break;
	    }
	    /*
	     * check for "noname" for booleans
	     */
	    else if (op->o_putfunc == put_bool
	      && EQSTR(str, "no", 2) && EQSTR(str + 2, op->o_name, len - 2))
	    {
		*(bool *)op->o_opt = FALSE;	/* NOSTRICT */
		break;
	    }

	/*
	 * skip to start of next option name
	 */
	while (*sp && !isalpha(*sp))
	    sp++;
	str = sp;
    }
}

/*
 * strucpy:
 *	Copy string using unctrl for things
 */

void
strucpy(char *s1, char *s2, int len)
{
    if (len > MAXINP)
	len = MAXINP;
    while (len--)
    {
	if (isprint(*s2) || *s2 == ' ')
	    *s1++ = *s2;
	s2++;
    }
    *s1 = '\0';
}
