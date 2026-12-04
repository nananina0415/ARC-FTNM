#pragma once

#include "records.h"

enum { NAME_COLUMNS = 10 };

typedef struct {
    uint16_t value[RECORD_NAME_MAX + 1];
    uint16_t initial, vowel, final;
    int selection;
    bool latin;
} NameEntry;

const uint16_t *name_keys(const NameEntry *entry);
int name_key_count(const NameEntry *entry);
void name_move(NameEntry *entry, int horizontal, int vertical);
void name_choose(NameEntry *entry);
void name_erase(NameEntry *entry);
bool name_type(NameEntry *entry, const char *utf8);
bool name_confirm(NameEntry *entry);
