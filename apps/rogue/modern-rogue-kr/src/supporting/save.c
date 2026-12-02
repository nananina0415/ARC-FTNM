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
#include <time.h>
#include <curses.h>
#include "core/rogue.h"
#include "core/save_slot.h"
#include "core/score.h"
#include "game/ui/front_screen.h"
#include "game/ui/glyph_bitmap.h"
#include "platform/storage.h"

enum { SAVE_HEADER_BYTES = 80, AUTO_SAVE_SECONDS = 60 };
static const char slot_name_marker[] = "slot:";
static const char run_name_marker[] = "run:";
static const char password_marker[] = "PASS";

extern char version[], encstr[];

static int active_slot = SAVE_SLOT_NONE;
/* 같은 슬롯의 모험을 동시에 이어서 진행할 수 없도록 실행 중 잠금을 보유한다. */
static FILE *active_slot_lock;
static char active_slot_name[SAVE_SLOT_NAME_BYTES];
static char active_password[SAVE_PASSWORD_BYTES];
static char legacy_save[MAXSTR];
static bool save_changed, adventure_finished;
static time_t last_auto_save;

void reset_save_slot(void)
{
    if (active_slot_lock)
        fclose(active_slot_lock);
    active_slot_lock = NULL;
    active_slot = SAVE_SLOT_NONE;
    active_slot_name[0] = '\0';
    memset(active_password, 0, sizeof active_password);
    legacy_save[0] = '\0';
    save_changed = adventure_finished = FALSE;
    last_auto_save = time(NULL);
}

void set_save_password(const char *password)
{
    memset(active_password, 0, sizeof active_password);
    snprintf(active_password, sizeof active_password, "%s", password);
}

int current_save_slot(void)
{
    return active_slot;
}

void mark_save_changed(void)
{
    save_changed = TRUE;
}

static bool save_data_path(const char *name, char path[MAXSTR])
{
    char directory[MAXSTR] = "";
    if (!getenv("ROGUE_REPLAY_DIRECTORY") && !rogue_user_data_path(directory, sizeof directory))
        return FALSE;
    int length = snprintf(path, MAXSTR, "%s%s", directory, name);
    return length >= 0 && length < MAXSTR;
}

static bool save_slot_path(int slot, char path[MAXSTR])
{
    if (slot < 0 || slot >= SAVE_SLOT_COUNT)
        return FALSE;
    char name[32];
    snprintf(name, sizeof name, "rogue-slot-%d.save", slot + 1);
    return save_data_path(name, path);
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

static bool order_path(char path[MAXSTR])
{
    return save_data_path("rogue-slot-order.save", path);
}

static void read_save_slot_order(int order[SAVE_SLOT_COUNT])
{
    char path[MAXSTR];
    unsigned char stored[SAVE_SLOT_COUNT];
    bool seen[SAVE_SLOT_COUNT] = {0};
    int count = 0;
    FILE *input = order_path(path) ? md_open_utf8_file(path, "rb") : NULL;
    if (input) {
        size_t size = fread(stored, 1, sizeof stored, input);
        fclose(input);
        for (size_t i = 0; i < size; ++i) {
            unsigned int slot = stored[i];
            if (slot < SAVE_SLOT_COUNT && !seen[slot]) {
                order[count++] = (int)slot;
                seen[slot] = TRUE;
            }
        }
    }
    for (int slot = 0; slot < SAVE_SLOT_COUNT; ++slot)
        if (!seen[slot])
            order[count++] = slot;
}

static FILE *open_temporary_save(const char *path, char temporary[MAXSTR + sizeof ".tmp"])
{
    snprintf(temporary, MAXSTR + sizeof ".tmp", "%s.tmp", path);
    rogue_remove_file(temporary);
    return md_open_utf8_file(temporary, "wbx");
}

static bool finish_save_write(FILE *output, const char *temporary, const char *path, bool saved)
{
    if (fclose(output) != 0)
        saved = FALSE;
    if (saved)
        saved = rogue_replace_file(temporary, path);
    if (!saved)
        rogue_remove_file(temporary);
    return saved;
}

static bool record_slot_access(const char *path, const int order[SAVE_SLOT_COUNT], int slot)
{
    if (order[0] == slot && rogue_path_exists(path))
        return TRUE;
    unsigned char stored[SAVE_SLOT_COUNT];
    stored[0] = (unsigned char)slot;
    int next = 1;
    for (int i = 0; i < SAVE_SLOT_COUNT; ++i)
        if (order[i] != slot)
            stored[next++] = (unsigned char)order[i];
    char temporary[MAXSTR + sizeof ".tmp"];
    FILE *output = open_temporary_save(path, temporary);
    return output && finish_save_write(output, temporary, path,
                                       fwrite(stored, 1, sizeof stored, output) == sizeof stored);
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

static const char *run_name(const char *header)
{
    const char *line = strchr(header, '\n');
    return line && strncmp(line + 1, run_name_marker, sizeof run_name_marker - 1) == 0
           ? line + sizeof run_name_marker : NULL;
}

static const char *name_in_header(const char *header)
{
    const char *name = run_name(header);
    if (name)
        return name;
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
    if (rogue_save_file_info(input, path, NULL, FALSE) && read_save_header(input, header)) {
        snprintf(info->name, sizeof info->name, "%s", name_in_header(header));
        info->readable = legacy || info->name[0];
        if (info->readable && text_is_blank(info->name))
            snprintf(info->name, sizeof info->name, "%s", ROGUE_DEFAULT_PLAYER_NAME);
    }
    fclose(input);
}

static bool read_save_password(FILE *input, char password[SAVE_PASSWORD_BYTES])
{
    /* SD의 저장 파일에서 비밀번호를 복구할 수 있도록 본문 뒤에 평문으로 둔다. */
    char marker[sizeof password_marker - 1];
    long body = ftell(input);
    return body >= 0 && fseek(input, -(long)(sizeof marker + SAVE_PASSWORD_BYTES), SEEK_END) == 0 &&
           ftell(input) > body &&
           fread(marker, 1, sizeof marker, input) == sizeof marker &&
           memcmp(marker, password_marker, sizeof marker) == 0 &&
           fread(password, 1, SAVE_PASSWORD_BYTES, input) == SAVE_PASSWORD_BYTES &&
           password[SAVE_PASSWORD_BYTES - 1] == '\0' && fseek(input, body, SEEK_SET) == 0;
}

static bool serialize_save(FILE *output, const char *name)
{
    char header[SAVE_HEADER_BYTES] = {0};
    int length = snprintf(header, sizeof header, "%d x %d\n%s%s", NUMLINES, NUMCOLS,
                          run_name_marker, name);
    size_t version_size = strlen(version) + 1;
    return length >= 0 && (size_t)length < sizeof header &&
           encwrite(version, version_size, output) == version_size &&
           encwrite(header, sizeof header, output) == sizeof header &&
           rs_save_file(output) == 0 &&
           fwrite(password_marker, 1, sizeof password_marker - 1, output) == sizeof password_marker - 1 &&
           fwrite(active_password, 1, sizeof active_password, output) == sizeof active_password &&
           fflush(output) == 0;
}

static bool write_save_slot(const char *path, const char *name)
{
    char temporary[MAXSTR + sizeof ".tmp"];
    FILE *output = open_temporary_save(path, temporary);
    return output && finish_save_write(output, temporary, path, serialize_save(output, name));
}

static int choose_save_slot(const int order[SAVE_SLOT_COUNT])
{
    for (int slot = 0; slot < SAVE_SLOT_COUNT; ++slot) {
        char path[MAXSTR];
        if (save_slot_path(slot, path) && !rogue_path_exists(path))
            return slot;
    }
    return order[SAVE_SLOT_COUNT - 1];
}

static bool save_current_game(void)
{
    char index_path[MAXSTR];
    FILE *index_lock = order_path(index_path) ? lock_save_slot(index_path) : NULL;
    if (!index_lock)
        return FALSE;

    int order[SAVE_SLOT_COUNT];
    read_save_slot_order(order);
    int slot = active_slot == SAVE_SLOT_NONE ? choose_save_slot(order) : active_slot;
    char path[MAXSTR];
    FILE *slot_lock = NULL;
    bool saved = FALSE;
    if (save_slot_path(slot, path)) {
        slot_lock = active_slot_lock ? active_slot_lock : lock_save_slot(path);
        if (slot_lock) {
            if (!active_slot_name[0])
                snprintf(active_slot_name, sizeof active_slot_name, "%s", whoami);
            saved = write_save_slot(path, active_slot_name);
        }
    }
    if (saved) {
        active_slot = slot;
        active_slot_lock = slot_lock;
        save_changed = TRUE;
        saved = record_slot_access(index_path, order, slot);
        if (saved && legacy_save[0]) {
            saved = rogue_remove_file(legacy_save) || !rogue_path_exists(legacy_save);
            if (saved)
                legacy_save[0] = '\0';
        }
    } else if (slot_lock && slot_lock != active_slot_lock) {
        fclose(slot_lock);
    }
    fclose(index_lock);
    if (saved)
        save_changed = FALSE;
    return saved;
}

static bool save_and_report(bool manual)
{
    last_auto_save = time(NULL);
    if (save_current_game()) {
        if (manual) {
            mpos = 0;
            msg(lang_text(TXT_SLOT_SAVED), active_slot + 1);
        }
        return TRUE;
    }
    mpos = 0;
    msg(lang_text(TXT_SLOT_SAVE_ERROR));
    return FALSE;
}

void save_game(void)
{
    save_and_report(TRUE);
}

void save_initial_game(void)
{
    mark_save_changed();
    save_and_report(FALSE);
}

void maybe_auto_save(void)
{
    time_t now = time(NULL);
    if (save_changed && now - last_auto_save >= AUTO_SAVE_SECONDS) {
        last_auto_save = now;
        save_current_game();
    }
}

bool save_before_leaving(void)
{
    return adventure_finished || !save_changed || save_and_report(FALSE);
}

bool complete_save_slot(void)
{
    adventure_finished = TRUE;
    char path[MAXSTR];
    bool removed = TRUE;
    if (active_slot != SAVE_SLOT_NONE && save_slot_path(active_slot, path))
        removed = rogue_remove_file(path) || !rogue_path_exists(path);
    if (legacy_save[0] && !rogue_remove_file(legacy_save) && rogue_path_exists(legacy_save))
        removed = FALSE;
    return removed;
}

void auto_save(int sig)
{
    NOOP(sig);
    md_ignoreallsignals();
    if (!adventure_finished && save_changed)
        save_current_game();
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
    if (game_screen)
        return FALSE;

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

    char password[SAVE_PASSWORD_BYTES] = "";
    if (run_name(header)) {
        if (!read_save_password(input, password)) {
            error = lang_text(TXT_RESTORE_BAD_HEADER);
            goto failed;
        }
        if (*password && !front_check_save_password(password))
            goto failed;
    }
    init_game_screen();
    setup();

    if (rs_restore_file(input) != 0 || !playing || pstats.s_hpt <= 0 ||
        hero.y < 1 || hero.y >= STATLINE || hero.x < 0 || hero.x >= NUMCOLS ||
        hungry_state < 0 || hungry_state > 3 || inv_type < INV_OVER || inv_type > INV_CLEAR) {
        error = lang_text(TXT_RESTORE_BAD_DUNGEON);
        goto failed;
    }
    if (text_is_blank(whoami))
        snprintf(whoami, MAXSTR, "%s", ROGUE_DEFAULT_PLAYER_NAME);

    fclose(input);
    if (from_slot) {
        char index_path[MAXSTR];
        FILE *index_lock = order_path(index_path) ? lock_save_slot(index_path) : NULL;
        bool updated = FALSE;
        if (index_lock) {
            int order[SAVE_SLOT_COUNT];
            read_save_slot_order(order);
            updated = record_slot_access(index_path, order, slot);
            fclose(index_lock);
        }
        if (!updated) {
            fclose(lock);
            error = lang_text(TXT_SLOT_SAVE_ERROR);
            goto report_failure;
        }
        active_slot = slot;
        active_slot_lock = lock;
        const char *slot_name = name_in_header(header);
        snprintf(active_slot_name, sizeof active_slot_name, "%s", text_is_blank(slot_name) ? whoami : slot_name);
    } else {
        snprintf(legacy_save, sizeof legacy_save, "%s", path);
    }
    set_save_password(password);
    last_auto_save = time(NULL);
    reset_game_command();
    reset_game_direction();
    reset_player_facing();
    last_dir = l_last_dir = '\0';
    running = again = to_death = FALSE;
    count = max_hit = mpos = 0;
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
    if (error) {
        fputs(error, stderr);
        fputc('\n', stderr);
    }
    return FALSE;
}

bool restore(const char *file)
{
    char path[MAXSTR];
    int length = snprintf(path, sizeof path, "%s", strcmp(file, "-r") == 0 ? file_name : file);
    if (length <= 0 || (size_t)length >= sizeof path)
        return FALSE;
    for (int slot = 0; slot < SAVE_SLOT_COUNT; ++slot) {
        char numbered[MAXSTR];
        if (save_slot_path(slot, numbered) && strcmp(path, numbered) == 0)
            return restore_file(path, slot);
    }
    return restore_file(path, SAVE_SLOT_NONE);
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
