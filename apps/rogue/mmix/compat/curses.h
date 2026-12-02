#ifndef ROGUE_NNIX_CURSES_H
#define ROGUE_NNIX_CURSES_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef uint16_t chtype;
enum { OK = 0, ERR = -1, FALSE = 0, TRUE = 1, A_CHARTEXT = 255,
       A_STANDOUT = 1 << 8, A_REVERSE = 1 << 9 };

typedef struct {
    int rows, cols, y, x;
    chtype attributes;
    chtype *cells;
} WINDOW;

extern WINDOW *curscr;
WINDOW *initscr(void);
WINDOW *newpad(int rows, int cols);
int delwin(WINDOW *window);
int endwin(void);
bool isendwin(void);
int refresh(void);
int wmove(WINDOW *window, int y, int x);
chtype winch(const WINDOW *window);
int waddch(WINDOW *window, chtype cell);
int waddstr(WINDOW *window, const char *text);
int wclrtoeol(WINDOW *window);
int wclear(WINDOW *window);
int wstandout(WINDOW *window);
int wstandend(WINDOW *window);
int copywin(const WINDOW *from, WINDOW *to, int from_y, int from_x,
            int to_y, int to_x, int last_y, int last_x, bool overlay);
int mvwprintw(WINDOW *window, int y, int x, const char *format, ...);
const char *unctrl(chtype cell);

#define getcurx(window) ((window)->x)
#define getcury(window) ((window)->y)
#define getmaxx(window) ((window)->cols)
#define getmaxy(window) ((window)->rows)
#define getyx(window, row, column) ((row) = getcury(window), (column) = getcurx(window))
#define getmaxyx(window, row, column) ((row) = getmaxy(window), (column) = getmaxx(window))

static inline chtype mvwinch(WINDOW *window, int y, int x)
{
    return wmove(window, y, x) == OK ? winch(window) : (chtype)ERR;
}
static inline int mvwaddch(WINDOW *window, int y, int x, chtype cell)
{
    return wmove(window, y, x) == OK ? waddch(window, cell) : ERR;
}
static inline int mvwaddstr(WINDOW *window, int y, int x, const char *text)
{
    return wmove(window, y, x) == OK ? waddstr(window, text) : ERR;
}
static inline int clearok(WINDOW *window, bool enabled) { (void)window; (void)enabled; return OK; }
static inline int idlok(WINDOW *window, bool enabled) { return clearok(window, enabled); }
static inline int leaveok(WINDOW *window, bool enabled) { return clearok(window, enabled); }
static inline int keypad(WINDOW *window, bool enabled) { return clearok(window, enabled); }
static inline int touchwin(WINDOW *window) { (void)window; return OK; }
static inline int raw(void) { return OK; }
static inline int noecho(void) { return OK; }
static inline int baudrate(void) { return 9600; }
static inline int curs_set(int mode) { (void)mode; return 0; }
static inline int mvcur(int y, int x, int new_y, int new_x)
{
    (void)y; (void)x; (void)new_y; (void)new_x;
    return OK;
}
static inline char erasechar(void) { return '\b'; }
static inline char killchar(void) { return 21; }

#endif
