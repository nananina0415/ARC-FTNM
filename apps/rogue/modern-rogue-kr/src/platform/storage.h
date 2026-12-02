#ifndef ROGUE_STORAGE_H
#define ROGUE_STORAGE_H

#include <stdbool.h>
#include <stdio.h>
#include <time.h>

bool rogue_user_data_path(char *path, size_t size);
bool rogue_path_exists(const char *path);
bool rogue_save_file_info(FILE *input, const char *path, time_t *modified, bool check_links);
bool rogue_remove_file(const char *path);
bool rogue_replace_file(const char *temporary, const char *path);
FILE *md_open_utf8_file(const char *path, const char *mode);

#endif
