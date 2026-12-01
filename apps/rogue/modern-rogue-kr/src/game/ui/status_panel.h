#ifndef ROGUE_STATUS_PANEL_H
#define ROGUE_STATUS_PANEL_H

#include <stddef.h>
#include <stdint.h>

enum { DUNGEON_ROWS = STATLINE - 1, PANEL_ROWS = 7, HINT_ROW = DUNGEON_ROWS + PANEL_ROWS,
       DISPLAY_ROWS = HINT_ROW + 1 };

void clear_panel_messages(void);
void reset_status_panel(void);
void append_panel_message(const uint16_t *text);
void select_messages_tab(void);
void draw_status_panel(const uint16_t *message, const char *hint);
void draw_panel_hint(const char *hint);
int read_panel_command(int open_inventory);
int panel_option_summary(int index, char *text, size_t size);

#endif
