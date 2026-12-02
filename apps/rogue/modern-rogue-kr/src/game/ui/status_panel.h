#ifndef ROGUE_STATUS_PANEL_H
#define ROGUE_STATUS_PANEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { DUNGEON_ROWS = STATLINE - 1, PANEL_ROWS = 7, HINT_ROW = DUNGEON_ROWS + PANEL_ROWS,
       DISPLAY_ROWS = HINT_ROW + 1 };

void clear_panel_messages(void);
void reset_status_panel(void);
void append_panel_message(const uint16_t *text);
void archive_panel_messages(const uint16_t *text);
void draw_status_panel(const uint16_t *message, const char *hint);
void draw_panel_hint(const char *hint);
enum panel_entry { PANEL_TABS, PANEL_INVENTORY, PANEL_OPTIONS, PANEL_CONTROLS, PANEL_HELP };
enum panel_option_result { PANEL_OPTION_DONE, PANEL_OPTION_LEAVE, PANEL_OPTION_FAILED };

char read_panel_command(enum panel_entry entry, THING **selected_item);
int panel_option_count(void);
bool panel_option_editing(void);
void panel_option_summary(int index, char *text, size_t size, int columns);
enum panel_option_result edit_panel_option(int index);

#endif
