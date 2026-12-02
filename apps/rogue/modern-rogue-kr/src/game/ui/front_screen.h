#ifndef ROGUE_FRONT_SCREEN_H
#define ROGUE_FRONT_SCREEN_H

#include "core/score.h"
#include "core/save_slot.h"

enum { FRONT_NEW, FRONT_LOAD, FRONT_QUIT };
enum { SCORE_NAME_COLUMNS = 22 };

#ifdef ROGUE_NNIX
enum text_panel_result { TEXT_PANEL_CANCELLED, TEXT_PANEL_ACCEPTED, TEXT_PANEL_LEAVE };
enum text_panel_result front_edit_panel_text(char *value, size_t capacity, const char *label);
#endif
int front_menu(int *load_slot, const char *error);
bool front_new_game_name(char name[SAVE_SLOT_NAME_BYTES], const char *default_name);
bool front_new_game_password(char password[SAVE_PASSWORD_BYTES]);
bool front_check_save_password(const char *password);
/* 점수 배열의 소유권은 다음 타이틀 화면으로 넘어간다. */
void front_set_score_result(SCORE *scores, int rank);

#endif
