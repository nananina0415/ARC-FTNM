#ifndef GAME2048_RECORDS_H
#define GAME2048_RECORDS_H

#include <stdbool.h>
#include <stdint.h>

enum { RECORD_LIMIT = 10 };

typedef struct {
    uint64_t generation;
    uint64_t best_score;
    uint64_t times_ms[RECORD_LIMIT];
    uint64_t tiles[RECORD_LIMIT];
} rankings_t;

typedef struct {
    rankings_t rankings;
    bool dirty;
} records_t;

void records_load(records_t* records);
void records_update_best(records_t* records, uint64_t score);
void records_add_time(records_t* records, uint64_t elapsed_ms);
void records_add_tile(records_t* records, uint64_t tile);
bool records_save(records_t* records);

#endif
