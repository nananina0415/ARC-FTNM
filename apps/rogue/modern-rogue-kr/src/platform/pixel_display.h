#ifndef ROGUE_PIXEL_DISPLAY_H
#define ROGUE_PIXEL_DISPLAY_H

#include <stdint.h>
#include "game/ui/dungeon_tiles.h"

enum { PIXEL_CLOSE = -1, PIXEL_TIMEOUT = -2 };
enum { UI_LEFT = 0x10000, UI_DOWN, UI_UP, UI_RIGHT, UI_CLICK };
void pixel_begin(int width, int height);
void pixel_clear(void);
void pixel_glyph(int x, int y, uint16_t glyph, int width, int invert);
void pixel_colored_glyph(int x, int y, uint16_t glyph, int width, int invert, uint32_t color);
void pixel_scaled_glyph(int x, int y, uint16_t glyph, int width, int scale);
void pixel_present(void);
void pixel_movement_input(int enabled);
#ifdef ROGUE_NNIX
void pixel_panel_inventory(int enabled);
void pixel_direction_input(int enabled);
#endif
void pixel_tile(int x, int y, const dungeon_visual *visual, int invert, uint32_t color);
int pixel_read_key(int timeout_ms);
int pixel_read_ui(int *column, int *row);
void pixel_text_input(int enabled);
uint64_t pixel_ticks(void);
int pixel_toggle_debug_grid(void);
void pixel_hide(void);
void pixel_show(void);
void pixel_flush_keys(void);

#endif
