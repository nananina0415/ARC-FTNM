#ifndef TETRIS_BGM_H
#define TETRIS_BGM_H

#include <stdbool.h>
#include <stdint.h>

enum { BGM_MAX_VOLUME = 100 };

int bgm_volume(void);
bool bgm_set_volume(int volume);
void bgm_start(uint64_t now_us);
void bgm_restart(uint64_t now_us);
void bgm_update(uint64_t now_us);
void bgm_stop(void);

#endif
