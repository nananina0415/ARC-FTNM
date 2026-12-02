#include <curses.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

static WINDOW terminal;
WINDOW *curscr = &terminal;
static bool ended;

WINDOW *initscr(void)
{
    ended = false;
    return curscr;
}

WINDOW *newpad(int rows, int cols)
{
    if (rows < 1 || cols < 1)
        return NULL;
    WINDOW *window = malloc(sizeof *window + (size_t)rows * cols * sizeof(chtype));
    if (window) {
        *window = (WINDOW){.rows = rows, .cols = cols, .cells = (chtype *)(window + 1)};
        wclear(window);
    }
    return window;
}

int delwin(WINDOW *window) { free(window); return OK; }
int endwin(void) { ended = true; return OK; }
bool isendwin(void) { return ended; }
int refresh(void) { ended = false; return OK; }

int wmove(WINDOW *window, int y, int x)
{
    if (!window || y < 0 || x < 0 || y >= window->rows || x >= window->cols)
        return ERR;
    window->y = y;
    window->x = x;
    return OK;
}

chtype winch(const WINDOW *window)
{
    return window->cells[window->y * window->cols + window->x];
}

int wclrtoeol(WINDOW *window)
{
    for (int x = window->x; x < window->cols; ++x)
        window->cells[window->y * window->cols + x] = ' ';
    return OK;
}

int wclear(WINDOW *window)
{
    for (int i = 0; i < window->rows * window->cols; ++i)
        window->cells[i] = ' ';
    return wmove(window, 0, 0);
}

int waddch(WINDOW *window, chtype cell)
{
    switch (cell & A_CHARTEXT) {
    case '\b':
        if (window->x)
            --window->x;
        return OK;
    case '\n':
        wclrtoeol(window);
        return wmove(window, window->y + 1, 0);
    case '\r':
        return wmove(window, window->y, 0);
    }
    window->cells[window->y * window->cols + window->x] = cell | window->attributes;
    if (window->x + 1 < window->cols) {
        ++window->x;
        return OK;
    }
    return wmove(window, window->y + 1, 0);
}

int waddstr(WINDOW *window, const char *text)
{
    for (; *text; ++text)
        if (waddch(window, (unsigned char)*text) == ERR)
            return ERR;
    return OK;
}

int wstandout(WINDOW *window) { window->attributes = A_STANDOUT; return OK; }
int wstandend(WINDOW *window) { window->attributes = 0; return OK; }

int copywin(const WINDOW *from, WINDOW *to, int from_y, int from_x,
            int to_y, int to_x, int last_y, int last_x, bool overlay)
{
    for (int y = to_y; y <= last_y && y < to->rows && from_y + y - to_y < from->rows; ++y)
        for (int x = to_x; x <= last_x && x < to->cols && from_x + x - to_x < from->cols; ++x) {
            chtype cell = from->cells[(from_y + y - to_y) * from->cols + from_x + x - to_x];
            if (!overlay || (cell & A_CHARTEXT) != ' ')
                to->cells[y * to->cols + x] = cell;
        }
    return OK;
}

int mvwprintw(WINDOW *window, int y, int x, const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    return mvwaddstr(window, y, x, text);
}

const char *unctrl(chtype cell)
{
    static char text[3];
    cell &= A_CHARTEXT;
    if (cell < 32 || cell == 127) {
        text[0] = '^';
        text[1] = cell == 127 ? '?' : (char)(cell + '@');
        text[2] = '\0';
    } else {
        text[0] = (char)cell;
        text[1] = '\0';
    }
    return text;
}
