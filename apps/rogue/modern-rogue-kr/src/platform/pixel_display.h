#ifndef ROGUE_PIXEL_DISPLAY_H
#define ROGUE_PIXEL_DISPLAY_H

#include <stdint.h>

enum { PIXEL_CLOSE = -1 };
void pixel_begin(int width, int height);
void pixel_clear(void);
void pixel_glyph(int x, int y, uint16_t glyph, int width, int invert);
void pixel_present(void);
int pixel_read_key(void);
int pixel_toggle_debug_grid(void);
void pixel_hide(void);
void pixel_flush_keys(void);

#endif
