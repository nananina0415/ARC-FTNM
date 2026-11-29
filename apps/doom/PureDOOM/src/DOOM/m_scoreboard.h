#ifndef M_SCOREBOARD_H
#define M_SCOREBOARD_H

#ifdef DOOM_SCOREBOARD

#include "DOOM.h"
#include "doomdef.h"

void SB_Init(const char* config, char* const* wad_paths);
void SB_OfferRecord(int episode, int map, skill_t skill, int ticks);
doom_boolean SB_EnteringName(void);
const doom_char_t* SB_Name(void);
doom_boolean SB_NameKey(int key);
void SB_DrawBoard(void);
void SB_CycleGroup(int step);
void SB_DrawName(void);
void SB_DrawError(void);

#endif

#endif
