#ifndef ROGUE_FRONT_SCREEN_H
#define ROGUE_FRONT_SCREEN_H

#include "core/score.h"
#include "core/save_slot.h"

enum { FRONT_NEW, FRONT_LOAD, FRONT_QUIT };
enum { SCORE_NAME_COLUMNS = 22 };

int front_load_slot(bool in_game);
int front_menu(int *load_slot, const char *error);
bool front_save_slot(int *slot, char name[SAVE_SLOT_NAME_BYTES], bool *replace);
void front_enter_score_name(int grave_name_row, int grave_name_column);
void front_scoreboard(const SCORE *scores, int selected);

#endif
