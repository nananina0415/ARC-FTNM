/*
 * Various input/output functions
 *
 * @(#)io.c	4.32 (Berkeley) 02/05/99
 */

#include <stdarg.h>
#include <curses.h>
#include <ctype.h>
#include <string.h>
#include "core/rogue.h"

static char msgbuf[MAXSTR];
static size_t message_bytes;
static void doadd(const char *fmt, va_list args);

void reset_game_messages(void)
{
    msgbuf[0] = '\0';
    message_bytes = 0;
}

/* VARARGS1 */
void
msg(const char *fmt, ...)
{
    va_list args;

    if (*fmt == '\0')
    {
	mpos = set_game_message("");
	return;
    }
    /*
     * otherwise add to the message and flush it out
     */
    va_start(args, fmt);
    doadd(fmt, args);
    va_end(args);
    endmsg();
}

/*
 * addmsg:
 *	Add things to the current message
 */
/* VARARGS1 */
void
addmsg(const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    doadd(fmt, args);
    va_end(args);
}

/*
 * endmsg:
 *	조합한 메시지를 현재 활동의 로그에 표시한다.
 */
void
endmsg(void)
{
    if (!message_bytes)
        return;
    if (save_msg)
	strcpy(huh, msgbuf);
    if (mpos)
        look(FALSE);
    /*
     * All messages should start with uppercase, except ones that
     * start with a pack addressing character
     */
    if (msgbuf[0] >= 'a' && msgbuf[0] <= 'z' && !lower_msg && msgbuf[1] != ')')
	msgbuf[0] += 'A' - 'a';
    mpos = set_game_message(msgbuf);
    message_bytes = 0;
    msgbuf[0] = '\0';
    refresh_game_window(game_screen);
}

/*
 * doadd:
 *	Perform an add onto the message buffer
 */
static void
doadd(const char *fmt, va_list args)
{
    size_t space = sizeof msgbuf - message_bytes;
    int written = vsnprintf(msgbuf + message_bytes, space, fmt, args);
    if (written < 0)
        msgbuf[message_bytes] = '\0';
    else
        message_bytes += (size_t)written < space ? (size_t)written : space - 1;
}

/*
 * step_ok:
 *	Returns true if it is ok to step on ch
 */
int
step_ok(int ch)
{
    switch (ch)
    {
	case ' ':
	case '|':
	case '-':
	    return FALSE;
	default:
	    return (!isalpha(ch));
    }
}

/*
 * readchar:
 *	Reads and returns a character, checking for gross input errors
 */
int
readchar_timeout(int timeout_ms)
{
    int ch = dungeon_input(timeout_ms);

    if (ch == 3)
    {
	quit(0);
        return(27);
    }

    return(ch);
}

char
readchar(void)
{
    return (char)readchar_timeout(-1);
}

/*
 * wait_for
 *	Sit around until the guy types the right key
 */
void
wait_for(int ch)
{
    register char c;

    if (ch == '\n')
        while ((c = readchar()) != '\n' && c != '\r')
	    continue;
    else
        while (readchar() != ch)
	    continue;
}

/*
 * show_win:
 *	Function used to display a window and wait before returning
 */
void
show_win(const char *message)
{
    WINDOW *win;

    win = hw;
    msg("%s", message);
    set_dungeon_hint(lang_text(TXT_HINT_RETURN_SPACE));
    touchwin(win);
    wmove(win, hero.y, hero.x);
    refresh_dungeon(win);
    wait_for(' ');
    set_dungeon_hint(NULL);
    clearok(curscr, TRUE);
    touchwin(game_screen);
}
