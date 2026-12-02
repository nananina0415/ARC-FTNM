#ifndef ROGUE_FRONT_SCREEN_H
#define ROGUE_FRONT_SCREEN_H

#include "core/score.h"
#include "core/save_slot.h"

enum { FRONT_NEW, FRONT_LOAD, FRONT_QUIT };
enum { SCORE_NAME_COLUMNS = 22 };

int front_load_slot(bool in_game);
#ifdef ROGUE_NNIX
enum text_panel_result { TEXT_PANEL_CANCELLED, TEXT_PANEL_ACCEPTED, TEXT_PANEL_LEAVE };
enum text_panel_result front_edit_panel_text(char *value, size_t capacity, const char *label);
#endif
int front_menu(int *load_slot, const char *error);
bool front_save_slot(int *slot, char name[SAVE_SLOT_NAME_BYTES], bool *replace);
void front_enter_score_name(int grave_name_row, int grave_name_column);
void front_scoreboard(const SCORE *scores, int selected);

#endif
