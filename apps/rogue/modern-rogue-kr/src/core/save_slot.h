#ifndef ROGUE_SAVE_SLOT_H
#define ROGUE_SAVE_SLOT_H

#include <stdbool.h>

enum { SAVE_SLOT_NONE = -1, SAVE_SLOT_COUNT = 20, SAVE_SLOT_LEGACY = SAVE_SLOT_COUNT,
       SAVE_SLOT_NAME_BYTES = 65, SAVE_PASSWORD_BYTES = 65 };

struct save_slot_info {
    char name[SAVE_SLOT_NAME_BYTES];
    bool occupied;
    bool readable;
};

void read_save_slot(int slot, struct save_slot_info *info);
void read_save_slot_order(int order[SAVE_SLOT_COUNT]);
bool restore_save_slot(int slot);
void reset_save_slot(void);
void set_save_password(const char *password);
int current_save_slot(void);
void mark_save_changed(void);
void maybe_auto_save(void);
bool save_before_leaving(void);
bool complete_save_slot(void);

#endif
