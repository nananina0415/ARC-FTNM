#ifndef ROGUE_SAVE_SLOT_H
#define ROGUE_SAVE_SLOT_H

#include <stdbool.h>
#include <time.h>

enum { SAVE_SLOT_NONE = -1, SAVE_SLOT_COUNT = 6, SAVE_SLOT_LEGACY = SAVE_SLOT_COUNT,
       SAVE_SLOT_NAME_BYTES = 65, SAVE_SLOT_NAME_COLUMNS = 40 };

struct save_slot_info {
    char name[SAVE_SLOT_NAME_BYTES];
    time_t saved_at;
    bool occupied;
    bool readable;
};

void read_save_slot(int slot, struct save_slot_info *info);
bool restore_save_slot(int slot);
void reset_save_slot(void);

#endif
