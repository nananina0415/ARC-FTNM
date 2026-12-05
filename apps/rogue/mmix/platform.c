#include <curses.h>
#include <stdlib.h>
#include <string.h>
#include "core/rogue.h"
#include "core/score.h"
#include "platform/pixel_display.h"
#include "platform/storage.h"
#include "fatfs/ff.h"
#include "sys.h"

unsigned int numscores = SCORE_DISPLAY_LIMIT;
bool allscore = TRUE;
static const char score_path[] = "rogue54.scr";
static char home_directory[] = "./";
extern time_t nnix_calendar_time(int year, int month, int day, int hour, int minute, int second);

bool rogue_user_data_path(char *path, size_t size)
{
    if (size < sizeof home_directory)
        return false;
    memcpy(path, home_directory, sizeof home_directory);
    return true;
}

static bool save_backup_path(const char *path, char backup[MAXSTR + sizeof ".bak"])
{
    size_t length = strlen(path);
    return length >= sizeof ".save" - 1 &&
           strcmp(path + length - (sizeof ".save" - 1), ".save") == 0 &&
           snprintf(backup, MAXSTR + sizeof ".bak", "%s.bak", path) < MAXSTR + (int)sizeof ".bak";
}

static void recover_save(const char *path)
{
    char backup[MAXSTR + sizeof ".bak"];
    if (save_backup_path(path, backup) && f_stat(path, NULL) == FR_NO_FILE)
        f_rename(backup, path);
}

FILE *md_open_utf8_file(const char *path, const char *mode)
{
    if (*mode == 'r')
        recover_save(path);
    if (strchr(mode, 'x') && f_stat(path, NULL) == FR_OK)
        return NULL;
    return fopen(path, mode);
}

bool rogue_path_exists(const char *path)
{
    recover_save(path);
    return f_stat(path, NULL) == FR_OK;
}

bool rogue_save_file_info(FILE *input, const char *path, time_t *modified, bool check_links)
{
    (void)input;
    (void)check_links;
    FILINFO info;
    if (f_stat(path, &info) != FR_OK || (info.fattrib & AM_DIR))
        return false;
    if (modified)
        *modified = nnix_calendar_time(1980 + (info.fdate >> 9), (info.fdate >> 5) & 15,
                                       info.fdate & 31, info.ftime >> 11,
                                       (info.ftime >> 5) & 63, 2 * (info.ftime & 31));
    return true;
}

bool rogue_remove_file(const char *path)
{
    char backup[MAXSTR + sizeof ".bak"];
    if (save_backup_path(path, backup)) {
        FRESULT removed = f_unlink(backup);
        if (removed != FR_OK && removed != FR_NO_FILE)
            return false;
    }
    return f_unlink(path) == FR_OK;
}

bool rogue_replace_file(const char *temporary, const char *path)
{
    FRESULT moved = f_rename(temporary, path);
    if (moved != FR_EXIST)
        return moved == FR_OK;

    char backup[MAXSTR + sizeof ".bak"];
    if (!save_backup_path(path, backup))
        return false;
    FRESULT removed = f_unlink(backup);
    if (removed != FR_OK && removed != FR_NO_FILE)
        return false;
    /* FAT에서 기존 파일을 교체하는 동안 이전 슬롯을 복구할 수 있어야 한다. */
    if (f_rename(path, backup) != FR_OK)
        return false;
    if (f_rename(temporary, path) != FR_OK) {
        f_rename(backup, path);
        return false;
    }
    f_unlink(backup);
    return true;
}

int md_unlink_open_file(char *path, FILE *input)
{
    return fclose(input) == 0 && rogue_remove_file(path) ? 0 : -1;
}

void open_score(void)
{
    if (scoreboard)
        return;
    scoreboard = fopen(score_path, "r+b");
    if (!scoreboard && f_stat(score_path, NULL) == FR_NO_FILE)
        scoreboard = fopen(score_path, "w+b");
}

bool lock_sc(void) { return scoreboard != NULL; }
void unlock_sc(void) { if (scoreboard) fflush(scoreboard); }
void setup(void) {}
void init_check(void) {}
void start_score(void) {}
void getltchars(void) {}
void resetltchars(void) {}
void playltchars(void) {}
void md_init(void) { kernel_init_fs(); }
void md_normaluser(void) {}
void md_onsignal_default(void) {}
void md_ignoreallsignals(void) {}
void md_tstpsignal(void) {}
void md_tstpresume(void) {}
int md_hasclreol(void) { return FALSE; }
int md_getpid(void) { return 0; }
int md_getuid(void) { return 0; }
int md_shellescape(void) { return -1; }
int md_chmod(char *path, int mode) { (void)path; (void)mode; return 0; }
bool md_lock_file(FILE *file) { return file != NULL; }
char *md_gethomedir(void) { return home_directory; }
void flush_type(void) { pixel_flush_keys(); }
