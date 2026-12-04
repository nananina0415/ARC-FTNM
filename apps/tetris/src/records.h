#pragma once

#include "utils.h"

enum { RECORD_COUNT = 10, RECORD_NAME_MAX = 12 };

typedef struct {
    uint32_t score;
    uint16_t name[RECORD_NAME_MAX + 1];
} Record;

typedef struct {
    Record entries[RECORD_COUNT];
    uint32_t generation;
    bool dirty;
} Records;

void records_load(Records *records);
int records_rank(const Records *records, uint32_t score);
int records_add(Records *records, uint32_t score, const uint16_t *name);
bool records_save(Records *records);
