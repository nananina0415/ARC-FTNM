#ifndef CATJUMP_AUDIO_H
#define CATJUMP_AUDIO_H

#include "game.h"

void audio_restart(void);
void audio_effect(sound_t sound);
void audio_update(const game_t* game, screen_t screen, uint64_t now);

#endif
