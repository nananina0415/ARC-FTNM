/*
 * save and restore routines
 *
 * @(#)save.c	4.33 (Berkeley) 06/01/83
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>
#include <signal.h>
#include <string.h>
#include <curses.h>
#include <SDL3/SDL.h>
#include "core/rogue.h"
#include "core/save_slot.h"
#include "core/score.h"
#include "game/ui/front_screen.h"
#include "platform/pixel_display.h"

enum { SAVE_HEADER_BYTES = 80 };
static const char slot_name_marker[] = "slot:";

extern char version[], encstr[];
static int active_slot = SAVE_SLOT_NONE;
static char active_slot_name[SAVE_SLOT_NAME_BYTES];

void reset_save_slot(void)
{
    active_slot = SAVE_SLOT_NONE;
    active_slot_name[0] = '\0';
}

static bool save_slot_path(int slot, char path[MAXSTR])
{
    if (slot < 0 || slot >= SAVE_SLOT_COUNT)
        return FALSE;
    bool replay = getenv("ROGUE_REPLAY_DIRECTORY") != NULL;
    char *directory = replay ? NULL : rogue_user_data_path();
    if (!directory && !replay)
        return FALSE;
    int length = snprintf(path, MAXSTR, "%srogue-slot-%d.save", replay ? "" : directory, slot + 1);
    SDL_free(directory);
    return length >= 0 && length < MAXSTR;
}

static FILE *lock_save_slot(const char *path)
{
    char lock_path[MAXSTR + sizeof ".lock"];
    snprintf(lock_path, sizeof lock_path, "%s.lock", path);
    FILE *lock = md_open_utf8_file(lock_path, "a+b");
    if (lock && !md_lock_file(lock)) {
        fclose(lock);
        return NULL;
    }
    return lock;
}

static bool read_save_header(FILE *input, char header[SAVE_HEADER_BYTES + 1])
{
    char saved_version[MAXSTR];
    size_t version_size = strlen(version) + 1;
    header[SAVE_HEADER_BYTES] = '\0';
    return version_size <= sizeof saved_version &&
           encread(saved_version, version_size, input) == version_size &&
           memcmp(saved_version, version, version_size) == 0 &&
           encread(header, SAVE_HEADER_BYTES, input) == SAVE_HEADER_BYTES;
}

static const char *name_in_header(const char *header)
{
    const char *line = strchr(header, '\n');
    if (line && strncmp(line + 1, slot_name_marker, sizeof slot_name_marker - 1) == 0)
        return line + sizeof slot_name_marker;
    return "";
}

void read_save_slot(int slot, struct save_slot_info *info)
{
    *info = (struct save_slot_info){0};
    char path[MAXSTR];
    bool legacy = slot == SAVE_SLOT_LEGACY;
    if (legacy)
        snprintf(path, sizeof path, "%s", file_name);
    else if (!save_slot_path(slot, path))
        return;

    FILE *input = legacy ? fopen(path, "rb") : md_open_utf8_file(path, "rb");
    if (!input) {
        SDL_PathInfo details;
        info->occupied = SDL_GetPathInfo(path, &details);
        return;
    }
    info->occupied = TRUE;
    struct stat details;
    char header[SAVE_HEADER_BYTES + 1];
    if (fstat(fileno(input), &details) == 0) {
        info->saved_at = details.st_mtime;
        if (S_ISREG(details.st_mode) && read_save_header(input, header)) {
            snprintf(info->name, sizeof info->name, "%s", name_in_header(header));
            info->readable = legacy || info->name[0];
        }
    }
    fclose(input);
}

static bool serialize_save(FILE *output, const char *name)
{
    /* 기존 저장 형식의 화면 크기 행 뒤에 슬롯 이름을 저장한다. */
    char header[SAVE_HEADER_BYTES] = {0};
    int length = snprintf(header, sizeof header, "%d x %d\n%s%s", NUMLINES, NUMCOLS,
                          name ? slot_name_marker : "", name ? name : "");
    size_t version_size = strlen(version) + 1;
    return length >= 0 && (size_t)length < sizeof header &&
           encwrite(version, version_size, output) == version_size &&
           encwrite(header, sizeof header, output) == sizeof header &&
           rs_save_file(output) == 0 && fflush(output) == 0;
}

static bool write_save_slot(int slot, const char *name, bool replace)
{
    char path[MAXSTR];
    if (!save_slot_path(slot, path))
        return FALSE;
    FILE *lock = lock_save_slot(path);
    if (!lock)
        return FALSE;
    SDL_PathInfo previous;
    if (!replace && SDL_GetPathInfo(path, &previous)) {
        fclose(lock);
        return FALSE;
    }

    char temporary[MAXSTR + sizeof ".tmp"];
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    SDL_RemovePath(temporary);
    FILE *output = md_open_utf8_file(temporary, "wbx");
    bool saved = FALSE;
    if (output) {
        saved = serialize_save(output, name);
        if (fclose(output) != 0)
            saved = FALSE;
        if (saved)
            saved = SDL_RenamePath(temporary, path);
        if (!saved)
            SDL_RemovePath(temporary);
    }
    fclose(lock);
    return saved;
}

void save_game(void)
{
    int slot = active_slot;
    char name[SAVE_SLOT_NAME_BYTES];
    bool replace;
    if (!front_save_slot(&slot, name, &replace)) {
        refresh_game_window(game_screen);
        return;
    }
    if (!write_save_slot(slot, name, replace)) {
        mpos = 0;
        msg(lang_text(TXT_SLOT_SAVE_ERROR));
        return;
    }
    finish_game();
}

void auto_save(int sig)
{
    NOOP(sig);
    md_ignoreallsignals();
    if (active_slot != SAVE_SLOT_NONE) {
        write_save_slot(active_slot, active_slot_name, FALSE);
    } else if (file_name[0]) {
        FILE *output = fopen(file_name, "wb");
        if (!output && md_chmod(file_name, 0600) == 0)
            output = fopen(file_name, "wb");
        if (output) {
            serialize_save(output, NULL);
            fclose(output);
            md_chmod(file_name, 0400);
        }
    }
    endwin();
    my_exit(0);
}

/*
 * restore:
 *	Restore a saved game from a file with elaborate checks for file
 *	integrity from cheaters
 */
static bool restore_file(char *path, int slot)
{
    bool from_slot = slot != SAVE_SLOT_NONE;
    FILE *lock = from_slot ? lock_save_slot(path) : NULL;
    FILE *input = from_slot ? (lock ? md_open_utf8_file(path, "rb") : NULL) : fopen(path, "rb");
    if (!input) {
        if (lock)
            fclose(lock);
        fprintf(stderr, lang_text(TXT_RESTORE_OPEN_ERROR), path);
        fputc('\n', stderr);
        return FALSE;
    }

    const char *error = NULL;
    struct stat details;
    if (fstat(fileno(input), &details) != 0 ||
        (
#ifdef MASTER
            !wizard &&
#endif
            (details.st_nlink != 1 || is_symlink(path)))) {
        error = lang_text(TXT_RESTORE_LINK);
        goto failed;
    }

    char header[SAVE_HEADER_BYTES + 1];
    if (!read_save_header(input, header) || (from_slot && !*name_in_header(header))) {
        error = lang_text(TXT_RESTORE_BAD_HEADER);
        goto failed;
    }

    char legacy_path[MAXSTR];
    snprintf(legacy_path, sizeof legacy_path, "%s", file_name);
    md_tstphold();
    init_game_screen();
    setup();

    if (rs_restore_file(input) != 0 || pstats.s_hpt <= 0) {
        error = lang_text(TXT_RESTORE_BAD_DUNGEON);
        goto failed;
    }

    bool consumed = TRUE;
#ifdef MASTER
    if (wizard) {
        fclose(input);
    } else
#endif
    if (from_slot) {
        fclose(input);
        consumed = SDL_RemovePath(path);
    } else {
        consumed = md_unlink_open_file(path, input) == 0;
#ifndef _WIN32
        fclose(input);
#endif
    }
    if (lock)
        fclose(lock);
    if (!consumed) {
        fputs(lang_text(TXT_RESTORE_DELETE), stderr);
        fputc('\n', stderr);
        return FALSE;
    }

    mpos = 0;
    md_tstpresume();
    snprintf(file_name, MAXSTR, "%s", from_slot ? legacy_path : path);
    active_slot = slot;
    if (from_slot)
        snprintf(active_slot_name, sizeof active_slot_name, "%s", name_in_header(header));
    clearok(game_screen, TRUE);
    clearok(curscr, TRUE);
    srand(md_getpid());
    set_dungeon_visible(TRUE);
    msg(lang_text(TXT_SLOT_LOADED), from_slot ? active_slot_name : lang_text(TXT_SLOT_LEGACY));
    return TRUE;

failed:
    fclose(input);
    if (lock)
        fclose(lock);
    fputs(error, stderr);
    fputc('\n', stderr);
    return FALSE;
}

bool restore(const char *file)
{
    char path[MAXSTR];
    int length = snprintf(path, sizeof path, "%s", strcmp(file, "-r") == 0 ? file_name : file);
    return length > 0 && (size_t)length < sizeof path && restore_file(path, SAVE_SLOT_NONE);
}

bool restore_save_slot(int slot)
{
    char path[MAXSTR];
    if (slot == SAVE_SLOT_LEGACY)
        return restore("-r");
    return save_slot_path(slot, path) && restore_file(path, slot);
}

/*
 * encwrite:
 *	Perform an encrypted write
 */

size_t
encwrite(const char *start, size_t size, FILE *outf)
{
    char *e1, *e2, fb;
    int temp;
    extern char statlist[];
    size_t o_size = size;
    e1 = encstr;
    e2 = statlist;
    fb = 0;

    while(size)
    {
	if (putc(*start++ ^ *e1 ^ *e2 ^ fb, outf) == EOF)
            break;

	temp = *e1++;
	fb = fb + ((char) (temp * *e2++));
	if (*e1 == '\0')
	    e1 = encstr;
	if (*e2 == '\0')
	    e2 = statlist;
	size--;
    }

    return(o_size - size);
}

/*
 * encread:
 *	Perform an encrypted read
 */
size_t
encread(char *start, size_t size, FILE *inf)
{
    char *e1, *e2, fb;
    int temp;
    size_t read_size;
    extern char statlist[];

    fb = 0;

    if ((read_size = fread(start, 1, size, inf)) == 0)
	return 0;

    e1 = encstr;
    e2 = statlist;

    size = read_size;
    while (size--)
    {
	*start++ ^= *e1 ^ *e2 ^ fb;
	temp = *e1++;
	fb = fb + (char)(temp * *e2++);
	if (*e1 == '\0')
	    e1 = encstr;
	if (*e2 == '\0')
	    e2 = statlist;
    }

    return(read_size);
}

enum { SCORE_LINE_BYTES = 100 };
static char scoreline[SCORE_LINE_BYTES + 1];
/*
 * read_scrore
 *	Read in the score file
 */
void
rd_score(SCORE *top_ten)
{
    unsigned int i;

	memset(top_ten, 0, numscores * sizeof *top_ten);
	if (scoreboard == NULL)
		return;

	rewind(scoreboard); 

	for(i = 0; i < numscores; i++)
    {
        if (encread(top_ten[i].sc_name, MAXSTR, scoreboard) != MAXSTR ||
            encread(scoreline, SCORE_LINE_BYTES, scoreboard) != SCORE_LINE_BYTES)
            break;
        top_ten[i].sc_name[MAXSTR - 1] = '\0';
        scoreline[SCORE_LINE_BYTES] = '\0';
        if (sscanf(scoreline, " %u %d %u %hu %d %x \n",
            &top_ten[i].sc_uid, &top_ten[i].sc_score,
            &top_ten[i].sc_flags, &top_ten[i].sc_monster,
            &top_ten[i].sc_level, &top_ten[i].sc_time) != 6 ||
            top_ten[i].sc_score < 0 || top_ten[i].sc_flags > 3)
            top_ten[i].sc_score = 0;
    }

	rewind(scoreboard); 
}

/*
 * write_scrore
 *	Read in the score file
 */
void
wr_score(SCORE *top_ten)
{
    unsigned int i;

	if (scoreboard == NULL)
		return;

	rewind(scoreboard);

    for(i = 0; i < numscores; i++)
    {
          memset(scoreline,0,100);
          encwrite(top_ten[i].sc_name, MAXSTR, scoreboard);
          sprintf(scoreline, " %u %d %u %hu %d %x \n",
              top_ten[i].sc_uid, top_ten[i].sc_score,
              top_ten[i].sc_flags, top_ten[i].sc_monster,
              top_ten[i].sc_level, top_ten[i].sc_time);
          encwrite(scoreline,100,scoreboard);
    }

	rewind(scoreboard); 
}
