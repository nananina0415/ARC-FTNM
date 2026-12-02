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
#include "core/save_slot.h"
#include "game/ui/glyph_bitmap.h"
#include "game/ui/status_panel.h"
#ifdef ROGUE_NNIX
#include "game/ui/front_screen.h"
#endif
#include "platform/pixel_display.h"

#define	EQSTR(a, b, c)	(strncmp(a, b, c) == 0)

#define MAXINP 50

enum option_kind { OPTION_LANGUAGE, OPTION_BOOL, OPTION_INVENTORY, OPTION_STRING };

typedef struct {
    const char *o_name;
    RogueText o_prompt;
    void *o_opt;
    enum option_kind kind;
} OPTION;

static const OPTION optlist[] = {
#if ROGUE_COLOR
    {"color", TXT_OPT_DUNGEON_COLOR, &dungeon_colors, OPTION_BOOL},
#endif
    {"language",  TXT_OPT_LANGUAGE,  NULL,         OPTION_LANGUAGE},
    {"terse",     TXT_OPT_TERSE,     &terse,       OPTION_BOOL},
    {"flush",     TXT_OPT_FLUSH,     &fight_flush, OPTION_BOOL},
    {"jump",      TXT_OPT_JUMP,      &jump,        OPTION_BOOL},
    {"seefloor",  TXT_OPT_SEE_FLOOR,  &see_floor,   OPTION_BOOL},
    {"passgo",    TXT_OPT_PASS_GO,   &passgo,      OPTION_BOOL},
    {"tombstone", TXT_OPT_TOMBSTONE, &tombstone,   OPTION_BOOL},
    {"inven",     TXT_OPT_INVENTORY, &inv_type,    OPTION_INVENTORY},
    {"name",      TXT_OPT_NAME,      whoami,       OPTION_STRING},
    {"fruit",     TXT_OPT_FRUIT,     fruit,        OPTION_STRING},
    /* 기존 환경 옵션으로 지정한 저장 파일은 불러오기에서 찾을 수 있다. */
    {"file",      TXT_OPT_SAVE_FILE, file_name,    OPTION_STRING}
};

static const RogueText inventory_labels[] = {
    [INV_OVER] = TXT_OPT_OVERLAY, [INV_SLOW] = TXT_OPT_MESSAGES, [INV_CLEAR] = TXT_OPT_FULLSCREEN
};
static int editing_option = -1;
static char option_draft[MAXSTR];

int panel_option_count(void)
{
    return sizeof optlist / sizeof *optlist - 1;
}

bool panel_option_editing(void)
{
    return editing_option >= 0;
}

void panel_option_summary(int index, char *text, size_t size, int columns)
{
    const OPTION *op = &optlist[index];
    const char *label = lang_text(op->o_prompt);
    const char *value = op->o_opt;
    switch (op->kind) {
    case OPTION_BOOL:
        value = lang_text(*(bool *)op->o_opt ? TXT_OPT_ENABLED : TXT_OPT_DISABLED);
        break;
    case OPTION_INVENTORY:
        value = lang_text(inventory_labels[*(int *)op->o_opt]);
        break;
    case OPTION_LANGUAGE:
        value = lang_text(lang_current() == LANG_KO ? TXT_LANGUAGE_KOREAN : TXT_LANGUAGE_ENGLISH);
        break;
    case OPTION_STRING:
        if (index == editing_option) {
            value = option_draft;
            int available = columns - (int)text_width(label) - (int)(sizeof ": |" - 1);
            int width = text_width(value);
            while (*value && width > available)
                width -= text_glyph_columns(decode_utf8(&value));
            snprintf(text, size, "%s: %s|", label, value);
            return;
        }
        break;
    }
    snprintf(text, size, "%s: %s", label, value);
}

static enum panel_option_result edit_string_option(int index, char *value)
{
    editing_option = index;
    snprintf(option_draft, sizeof option_draft, "%s", value);
#ifdef ROGUE_NNIX
    char draft[MAXINP + 1];
    snprintf(draft, sizeof draft, "%s", value);
    enum text_panel_result result = front_edit_panel_text(draft, sizeof draft, lang_text(optlist[index].o_prompt));
    editing_option = -1;
    if (result == TEXT_PANEL_ACCEPTED && strcmp(value, draft) != 0) {
        strcpy(value, draft);
        mark_save_changed();
    }
    return result == TEXT_PANEL_LEAVE ? PANEL_OPTION_LEAVE : PANEL_OPTION_DONE;
#else
    pixel_text_input(TRUE);
    int key;
    for (;;) {
        refresh_game_window(game_screen);
        int column, row;
        key = pixel_read_ui(&column, &row);
        if (key == PIXEL_CLOSE)
            leave(0);
        if (key == '\n' || key == '\r') {
            if (*option_draft && strcmp(value, option_draft) != 0) {
                strcpy(value, option_draft);
                mark_save_changed();
            }
            break;
        }
        if (key == ESCAPE || key == '\t')
            break;
        if (key == '\b' || key == 127)
            remove_text_character(option_draft);
        else
            append_text_character(option_draft, MAXINP + 1, MAXINP, key);
    }
    pixel_text_input(FALSE);
    editing_option = -1;
    return key == '\t' ? PANEL_OPTION_LEAVE : PANEL_OPTION_DONE;
#endif
}

enum panel_option_result edit_panel_option(int index)
{
    const OPTION *op = &optlist[index];
    switch (op->kind) {
    case OPTION_LANGUAGE:
        if (!lang_set(lang_current() == LANG_KO ? LANG_EN : LANG_KO))
            return PANEL_OPTION_FAILED;
        break;
    case OPTION_BOOL: {
        bool *enabled = op->o_opt;
        if (enabled == &see_floor && see_floor)
            erase_lamp(&hero, proom);
        *enabled = !*enabled;
        mark_save_changed();
        if (enabled == &see_floor && see_floor)
            look(FALSE);
        break;
    }
    case OPTION_INVENTORY: {
        int *layout = op->o_opt;
        *layout = (*layout + 1) % (sizeof inventory_labels / sizeof *inventory_labels);
        mark_save_changed();
        break;
    }
    case OPTION_STRING:
        return edit_string_option(index, op->o_opt);
    }
    return PANEL_OPTION_DONE;
}

/*
 * get_str:
 *	Set a string option
 */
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
    const OPTION *op;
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
	for (op = optlist; op < optlist + (sizeof optlist / sizeof *optlist); op++)
	    if (EQSTR(str, op->o_name, len))
	    {
		if (op->kind == OPTION_LANGUAGE)
		{
		    while (*sp && *sp != ',')
			sp++;
		    break;
		}
		if (op->kind == OPTION_BOOL)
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
		    if (op->kind == OPTION_INVENTORY)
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
	    else if (op->kind == OPTION_BOOL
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
