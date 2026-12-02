/*
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 *
 * @(#)main.c	4.22 (Berkeley) 02/05/99
 */

#ifndef ROGUE_NNIX
#include <locale.h>
#include <setjmp.h>
#endif
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#include <curses.h>
#include "rogue.h"
#include "game/ui/front_screen.h"

enum game_result { GAME_FINISHED = 1, GAME_RESTART, GAME_LOAD_FAILED, GAME_EXIT };
#ifdef ROGUE_NNIX
static void *game_return[5];
static int jump_result;
#define setjmp(buffer) (__builtin_setjmp(buffer) ? jump_result : 0)
#define longjmp(buffer, value) (jump_result = (value), __builtin_longjmp(buffer, 1))
#else
static jmp_buf game_return;
#endif
static bool game_active;
static char previous_player_name[SAVE_SLOT_NAME_BYTES];
#ifdef MASTER
static bool wizard_enabled;
#endif

static void playit(void);

static void prepare_game(void)
{
    reset_game_state();
    reset_save_slot();
    snprintf(file_name, MAXSTR, "%srogue.save", home);
    char *options = getenv("ROGUEOPTS");
    if (options)
        parse_opts(options);
    if (getenv("ROGUE_REPLAY_DIRECTORY"))
        strcpy(file_name, "rogue.save");
    if (!whoami[0])
        snprintf(whoami, MAXSTR, "%s", ROGUE_DEFAULT_PLAYER_NAME);
#ifdef MASTER
    wizard = wizard_enabled;
    if (wizard)
        player.t_flags |= SEEMONST;
#endif
}

static void seed_game(void)
{
    static unsigned int game_number;
    dnum = (int)((unsigned int)time(NULL) + (unsigned int)md_getpid() + game_number++);
#ifdef MASTER
    const char *wizard_seed = wizard ? getenv("SEED") : NULL;
    if (wizard_seed)
        dnum = atoi(wizard_seed);
#endif
    const char *replay_seed = getenv("ROGUE_REPLAY_SEED");
    if (replay_seed && getenv("ROGUE_REPLAY_DIRECTORY"))
        dnum = atoi(replay_seed);
    seed = dnum;
}

static void start_new_game(void)
{
#ifdef MASTER
    if (wizard)
        printf(lang_text(TXT_HELLO_WIZARD), whoami, dnum);
    else
#endif
        printf(lang_text(TXT_HELLO_TEXT), whoami);
    fflush(stdout);

    init_game_screen();
    init_probs();
    init_player();
    init_names();
    init_colors();
    init_stones();
    init_materials();
    setup();
    idlok(game_screen, TRUE);
    idlok(hw, TRUE);
#ifdef MASTER
    noscore = wizard;
#endif
    new_level();
    start_daemon(runners, 0, AFTER);
    start_daemon(doctor, 0, AFTER);
    fuse(swander, 0, WANDERTIME, AFTER);
    start_daemon(stomach, 0, AFTER);
    mark_save_changed();
}

static bool enter_new_game_identity(void)
{
    if (getenv("ROGUE_REPLAY_DIRECTORY"))
        return TRUE;
    char name[SAVE_SLOT_NAME_BYTES] = "";
    char password[SAVE_PASSWORD_BYTES] = "";
    const char *default_name = previous_player_name[0] ? previous_player_name : whoami;
    if (!front_new_game_name(name, default_name) || !front_new_game_password(password))
        return FALSE;
    snprintf(whoami, MAXSTR, "%s", name);
    snprintf(previous_player_name, sizeof previous_player_name, "%s", name);
    set_save_password(password);
    return TRUE;
}

static void show_demo_death(void)
{
    dnum = rnd(100);
    while (--dnum)
        rnd(100);
    purse = rnd(100) + 1;
    level = rnd(100) + 1;
    init_game_screen();
    getltchars();
    death(death_monst());
}

static enum game_result run_game(int load_slot, const char *load_file, bool demo)
{
    /* 전투나 입력 처리에서 게임이 끝나도 여기서 세션 자원을 정리한다. */
    enum game_result result;
    switch (setjmp(game_return)) {
    case GAME_RESTART:
        result = GAME_RESTART;
        break;
    case GAME_EXIT:
        result = GAME_EXIT;
        break;
    case GAME_FINISHED:
        result = GAME_FINISHED;
        break;
    default: {
        game_active = TRUE;
        seed_game();
        bool ready = TRUE;
        if (demo)
            show_demo_death();
        else if (load_file)
            ready = restore(load_file);
        else if (load_slot != SAVE_SLOT_NONE)
            ready = restore_save_slot(load_slot);
        else if (enter_new_game_identity())
            start_new_game();
        else {
            result = GAME_FINISHED;
            break;
        }
        if (ready)
            playit();
        result = ready ? GAME_FINISHED : GAME_LOAD_FAILED;
        break;
    }
    }
    game_active = FALSE;
    start_score();
    signal(SIGINT, SIG_DFL);
#ifdef SIGTSTP
    signal(SIGTSTP, SIG_DFL);
#endif
    md_onsignal_default();
    close_game_screen();
    prepare_game();
    return result;
}

static enum game_result play_game(int load_slot, const char *load_file, bool demo)
{
    enum game_result result = run_game(load_slot, load_file, demo);
    while (result == GAME_RESTART)
        result = run_game(SAVE_SLOT_NONE, NULL, FALSE);
    return result;
}

int main(int argc, char **argv)
{
#ifndef ROGUE_NNIX
    setlocale(LC_CTYPE, "");
#endif
    md_init();
    open_score();
    md_normaluser();
    lang_init();

#ifdef MASTER
    if (argc >= 2 && argv[1][0] == '\0' &&
        strcmp(PASSWD, md_crypt(md_getpass(lang_text(TXT_WIZARD_PASSWORD)), "mT")) == 0) {
        wizard_enabled = TRUE;
        --argc;
        ++argv;
    }
#endif

    snprintf(home, MAXSTR, "%s", md_gethomedir());
    prepare_game();
    if (argc == 2 && strcmp(argv[1], "-s") == 0) {
        noscore = TRUE;
        score(0, -1, 0);
        return 0;
    }
    init_check();

    enum game_result result = GAME_FINISHED;
    if (argc == 2 && strcmp(argv[1], "-d") == 0)
        result = play_game(SAVE_SLOT_NONE, NULL, TRUE);
    else if (argc == 2 && strcmp(argv[1], "--new") == 0)
        result = play_game(SAVE_SLOT_NONE, NULL, FALSE);
    else if (argc == 2)
        result = play_game(SAVE_SLOT_NONE, argv[1], FALSE);
    else if (argc == 3 && strcmp(argv[1], "--load") == 0)
        result = play_game(SAVE_SLOT_NONE, argv[2], FALSE);
    else if (argc == 3 && strcmp(argv[1], "--slot") == 0) {
        char *end;
        long slot = strtol(argv[2], &end, 10);
        if (end == argv[2] || *end || slot < 0 || slot > SAVE_SLOT_LEGACY)
            return 1;
        result = play_game((int)slot, NULL, FALSE);
    }
    if (result == GAME_LOAD_FAILED)
        return 1;
    if (result == GAME_EXIT)
        return 0;

    const char *error = NULL;
    for (;;) {
        int load_slot = SAVE_SLOT_NONE;
        if (front_menu(&load_slot, error) == FRONT_QUIT)
            return 0;
        result = play_game(load_slot, NULL, FALSE);
        if (result == GAME_EXIT)
            return 0;
        error = result == GAME_LOAD_FAILED ? lang_text(TXT_FRONT_LOAD_ERROR) : NULL;
    }
}

static bool confirm_game_action(RogueText prompt, RogueText controller_prompt)
{
#ifdef ROGUE_NNIX
    (void)prompt;
    msg(lang_text(controller_prompt));
    return readchar() == '\n';
#else
    (void)controller_prompt;
    msg(lang_text(prompt));
    int answer = readchar();
    return answer == 'y' || answer == 'Y';
#endif
}

void restart_game(void)
{
    bool confirmed = confirm_game_action(TXT_GAME_NEW_CONFIRM, TXT_NNIX_GAME_NEW_CONFIRM);
    msg("");
    if (confirmed && save_before_leaving())
        longjmp(game_return, GAME_RESTART);
}

void exit_game(void)
{
    bool confirmed = confirm_game_action(TXT_GAME_QUIT_CONFIRM, TXT_NNIX_GAME_QUIT_CONFIRM);
    msg("");
    if (confirmed && save_before_leaving())
        longjmp(game_return, GAME_EXIT);
}

void finish_game(void)
{
    if (game_active)
        longjmp(game_return, GAME_FINISHED);
    my_exit(0);
}

/*
 * endit:
 *	Exit the program abnormally.
 */

void
endit(int sig)
{
    NOOP(sig);
    fatal(lang_text(TXT_GOODBYE_TEXT));
}

/*
 * fatal:
 *	Exit the program, printing a message.
 */

void
fatal(const char *s)
{
    set_dungeon_visible(FALSE);
    write_result_text(NUMLINES - 2, s);
    refresh_game_window(game_screen);
    endwin();
    my_exit(0);
}

/*
 * rnd:
 *	Pick a very random number.
 */
int
rnd(int range)
{
    return range == 0 ? 0 : abs((int) RN) % range;
}

/*
 * roll:
 *	Roll a number of dice
 */
int
roll(int number, int sides)
{
    int dtotal = 0;

    while (number--)
	dtotal += rnd(sides)+1;
    return dtotal;
}

/*
 * tstp:
 *	Handle stop and start signals
 */

void
tstp(int ignored)
{
    int y, x;
    int oy, ox;
    int logical_y, logical_x;

	NOOP(ignored);

    /*
     * leave nicely
     */
    getyx(game_screen, logical_y, logical_x);
    getyx(curscr, oy, ox);
    mvcur(0, NUMCOLS - 1, NUMLINES - 1, 0);
    endwin();
    resetltchars();
    fflush(stdout);
	md_tstpsignal();

    /*
     * start back up again
     */
	md_tstpresume();
    raw();
    noecho();
    keypad(game_screen,1);
    playltchars();
    clearok(curscr, TRUE);
    refresh_game_window(game_screen);
    getyx(curscr, y, x);
    mvcur(y, x, oy, ox);
    wmove(game_screen, logical_y, logical_x);
    fflush(stdout);
}

/*
 * playit:
 *	The main loop of the program.  Loop until the game is over,
 *	refreshing things and looking at the proper times.
 */

static void
playit(void)
{
    char *opts;

    /*
     * set up defaults for slow terminals
     */

    if (baudrate() <= 1200)
    {
	terse = TRUE;
	jump = TRUE;
	see_floor = FALSE;
    }

    if (md_hasclreol())
	inv_type = INV_CLEAR;

    /*
     * parse environment declaration of options
     */
    if ((opts = getenv("ROGUEOPTS")) != NULL)
	parse_opts(opts);


    oldpos = hero;
    oldrp = roomin(&hero);
    while (playing)
	command();			/* Command execution */
}

/*
 * quit:
 *	Have player make certain, then exit.
 */

void
quit(int sig)
{
    int oy, ox;

    /*
     * Reset the signal in case we got here via an interrupt
     */
    if (!q_comm)
	mpos = 0;
    getyx(game_screen, oy, ox);
    if (confirm_game_action(TXT_GAME_TITLE_CONFIRM, TXT_NNIX_GAME_TITLE_CONFIRM))
    {
        if (!save_before_leaving()) {
            wmove(game_screen, oy, ox);
            refresh_game_window(game_screen);
            return;
        }
	signal(SIGINT, leave);
	set_dungeon_visible(FALSE);
	wclear(game_screen);
	write_result_text(2, lang_text(TXT_SCORE_QUIT));
	snprintf(prbuf, MAXSTR, lang_text(TXT_END_QUIT_GOLD), purse);
	write_result_text(NUMLINES - 2, prbuf);
	wmove(game_screen, NUMLINES - 1, 0);
	refresh_game_window(game_screen);
	score(purse, 1, 0);
        if (sig)
            my_exit(0);
	finish_game();
    }
    else
    {
	msg("");
	status();
	wmove(game_screen, oy, ox);
	refresh_game_window(game_screen);
	mpos = 0;
	count = 0;
	to_death = FALSE;
    }
}

/*
 * leave:
 *	Leave quickly, but curteously
 */

void
leave(int sig)
{
    static char buf[BUFSIZ];

    NOOP(sig);

    if (game_active && !save_before_leaving())
        return;

    setbuf(stdout, buf);	/* throw away pending output */

    if (!isendwin())
    {
	mvcur(0, NUMCOLS - 1, NUMLINES - 1, 0);
	endwin();
    }

    putchar('\n');
    my_exit(0);
}

/*
 * shell:
 *	Let them escape for a while
 */

void
shell()
{
#ifdef ROGUE_NNIX
    after = FALSE;
    return;
#endif
    /*
     * Set the terminal back to original mode
     */
    wmove(game_screen, NUMLINES-1, 0);
    refresh_game_window(game_screen);
    endwin();
    resetltchars();
    putchar('\n');
    in_shell = TRUE;
    after = FALSE;
    fflush(stdout);
    /*
     * Fork and do a shell
     */
    md_shellescape();

    printf(lang_text(TXT_TERMINAL_CONTINUE));
    fflush(stdout);
    noecho();
    raw();
    keypad(game_screen,1);
    playltchars();
    in_shell = FALSE;
    set_dungeon_hint(lang_text(TXT_HINT_RETURN_ENTER));
    refresh_game_window(game_screen);
    wait_for('\n');
    set_dungeon_hint(NULL);
    clearok(game_screen, TRUE);
}

/*
 * my_exit:
 *	Leave the process properly
 */

void
my_exit(int st)
{
    resetltchars();
    exit(st);
}

