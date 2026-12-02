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
#include <string.h>
#include <curses.h>
#include "core/rogue.h"
#include "core/save_slot.h"
#include "core/score.h"
#include "game/ui/front_screen.h"
#include "game/ui/status_panel.h"
#include "platform/storage.h"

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
    char directory[MAXSTR] = "";
    if (!replay && !rogue_user_data_path(directory, sizeof directory))
        return FALSE;
    int length = snprintf(path, MAXSTR, "%srogue-slot-%d.save", directory, slot + 1);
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
        info->occupied = rogue_path_exists(path);
        return;
    }
    info->occupied = TRUE;
    char header[SAVE_HEADER_BYTES + 1];
    if (rogue_save_file_info(input, path, &info->saved_at, FALSE) && read_save_header(input, header)) {
        snprintf(info->name, sizeof info->name, "%s", name_in_header(header));
        info->readable = legacy || info->name[0];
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
    if (!replace && rogue_path_exists(path)) {
        fclose(lock);
        return FALSE;
    }

    char temporary[MAXSTR + sizeof ".tmp"];
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    rogue_remove_file(temporary);
    FILE *output = md_open_utf8_file(temporary, "wbx");
    bool saved = FALSE;
    if (output) {
        saved = serialize_save(output, name);
        if (fclose(output) != 0)
            saved = FALSE;
        if (saved)
            saved = rogue_replace_file(temporary, path);
        if (!saved)
            rogue_remove_file(temporary);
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
    active_slot = slot;
    snprintf(active_slot_name, sizeof active_slot_name, "%s", name);
    msg(lang_text(TXT_SLOT_SAVED), name);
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
    struct restore_state *previous_state = NULL;
    WINDOW *previous_screen = game_screen;
    bool check_links = TRUE;
#ifdef MASTER
    check_links = !wizard;
#endif
    if (!rogue_save_file_info(input, path, NULL, check_links)) {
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
    if (previous_screen) {
        WINDOW *loaded_screen = newpad(NUMLINES, NUMCOLS);
        previous_state = loaded_screen ? begin_game_restore() : NULL;
        if (!previous_state) {
            if (loaded_screen)
                delwin(loaded_screen);
            error = lang_text(TXT_DUNGEON_ALLOCATION_ERROR);
            goto failed;
        }
        game_screen = loaded_screen;
    } else {
        init_game_screen();
        setup();
    }

    if (rs_restore_file(input) != 0 || !playing || pstats.s_hpt <= 0 ||
        hero.y < 1 || hero.y >= STATLINE || hero.x < 0 || hero.x >= NUMCOLS ||
        hungry_state < 0 || hungry_state > 3 || inv_type < INV_OVER || inv_type > INV_CLEAR) {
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
        consumed = rogue_remove_file(path);
    } else {
        consumed = md_unlink_open_file(path, input) == 0;
#if !defined(_WIN32) && !defined(ROGUE_NNIX)
        fclose(input);
#endif
    }
    if (lock)
        fclose(lock);
    if (!consumed) {
        error = lang_text(TXT_RESTORE_DELETE);
        goto report_failure;
    }
    if (previous_state) {
        finish_game_restore(previous_state, TRUE);
        delwin(previous_screen);
        reset_game_messages();
        reset_status_panel();
        clear_game_text();
    }
    reset_game_command();
    reset_game_direction();
    reset_player_facing();
    last_dir = l_last_dir = '\0';
    running = again = to_death = FALSE;
    count = max_hit = mpos = 0;
    snprintf(file_name, MAXSTR, "%s", from_slot ? legacy_path : path);
    active_slot = slot;
    if (from_slot)
        snprintf(active_slot_name, sizeof active_slot_name, "%s", name_in_header(header));
    clearok(game_screen, TRUE);
    clearok(curscr, TRUE);
    set_dungeon_visible(TRUE);
    msg(lang_text(TXT_SLOT_LOADED), from_slot ? active_slot_name : lang_text(TXT_SLOT_LEGACY));
    return TRUE;

failed:
    fclose(input);
    if (lock)
        fclose(lock);
report_failure:
    if (previous_state) {
        finish_game_restore(previous_state, FALSE);
        delwin(game_screen);
        game_screen = previous_screen;
    }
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
    extern char statlist[];
    const char *first = encstr, *second = statlist;
    unsigned char feedback = 0;
    size_t written = 0;
    unsigned char block[512];
    while (written < size) {
        size_t count = size - written;
        if (count > sizeof block)
            count = sizeof block;
        for (size_t i = 0; i < count; ++i) {
            block[i] = start[written + i] ^ *first ^ *second ^ feedback;
            feedback += (unsigned char)(*first++ * *second++);
            if (!*first)
                first = encstr;
            if (!*second)
                second = statlist;
        }
        size_t transferred = fwrite(block, 1, count, outf);
        written += transferred;
        if (transferred != count)
            break;
    }
    return written;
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
            encread(scoreline, SCORE_LINE_BYTES, scoreboard) != SCORE_LINE_BYTES) {
            top_ten[i] = (SCORE){0};
            break;
        }
        top_ten[i].sc_name[MAXSTR - 1] = '\0';
        scoreline[SCORE_LINE_BYTES] = '\0';
        int extra = 0;
        SCORE *entry = &top_ten[i];
        if (sscanf(scoreline, " %u %d %u %hu %d %x%n",
                   &entry->sc_uid, &entry->sc_score, &entry->sc_flags, &entry->sc_monster,
                   &entry->sc_level, &entry->sc_time, &extra) != 6 ||
            entry->sc_score < 0 || entry->sc_flags > 3) {
            *entry = (SCORE){0};
            continue;
        }
        unsigned long long turns;
        if (sscanf(scoreline + extra, " turns=%llu", &turns) == 1) {
            entry->sc_turns = (uint64_t)turns;
            entry->sc_has_turns = TRUE;
        }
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
        const SCORE *entry = &top_ten[i];
        memset(scoreline, 0, sizeof scoreline);
        encwrite(entry->sc_name, MAXSTR, scoreboard);
        int used = snprintf(scoreline, sizeof scoreline, " %u %d %u %hu %d %x",
                            entry->sc_uid, entry->sc_score, entry->sc_flags, entry->sc_monster,
                            entry->sc_level, entry->sc_time);
        if (entry->sc_has_turns && used >= 0 && used < SCORE_LINE_BYTES)
            snprintf(scoreline + used, sizeof scoreline - used, " turns=%llu",
                     (unsigned long long)entry->sc_turns);
        encwrite(scoreline, SCORE_LINE_BYTES, scoreboard);
    }

	rewind(scoreboard); 
}
