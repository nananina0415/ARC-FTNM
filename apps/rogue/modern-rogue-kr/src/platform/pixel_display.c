#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "pixel_display.h"
#include "platform/storage.h"
#include "lang/lang.h"
#include "game/ui/glyph_bitmap.h"

extern bool direction_open(int key);

static SDL_Window *window;
static SDL_Surface *frame;
static bool debug_mode;
static bool grid_visible;
static const unsigned char *replay_keys;
static const char *replay_directory;
static unsigned replay_step;
static bool replay_images;
static uint32_t *replay_screen;
static const char *pending_text;
static char *text_buffer;

bool rogue_user_data_path(char *path, size_t size)
{
    char *directory = SDL_GetPrefPath("Modern Rogue KR", "Rogue");
    if (!directory)
        return false;
    size_t length = SDL_strlcpy(path, directory, size);
    SDL_free(directory);
    return length < size;
}

bool rogue_path_exists(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info);
}

bool rogue_remove_file(const char *path)
{
    return SDL_RemovePath(path);
}

bool rogue_replace_file(const char *temporary, const char *path)
{
    return SDL_RenamePath(temporary, path);
}

static void display_error(void)
{
    fprintf(stderr, lang_text(TXT_DISPLAY_ERROR), SDL_GetError());
    exit(EXIT_FAILURE);
}

static bool SDLCALL repaint_on_expose(void *userdata, SDL_Event *event)
{
    (void)userdata;
    if (event->type == SDL_EVENT_WINDOW_EXPOSED && SDL_IsMainThread() && frame)
        pixel_present();
    return true;
}

static void close_display(void)
{
    SDL_RemoveEventWatch(repaint_on_expose, NULL);
    SDL_DestroySurface(frame);
    SDL_DestroyWindow(window);
    free(replay_screen);
    SDL_free(text_buffer);
    SDL_Quit();
}

void pixel_begin(int width, int height)
{
    if (!window) {
        replay_directory = getenv("ROGUE_REPLAY_DIRECTORY");
        if (replay_directory) {
            const char *keys = getenv("ROGUE_REPLAY_KEYS");
            replay_keys = (const unsigned char *)(keys ? keys : "");
            const char *step = getenv("ROGUE_REPLAY_STEP");
            if (step)
                replay_step = (unsigned)strtoul(step, NULL, 10);
            const char *images = getenv("ROGUE_REPLAY_IMAGES");
            replay_images = images && SDL_strcmp(images, "1") == 0;
        }
        const char *debug_setting = getenv("ROGUE_DEBUG");
        debug_mode = debug_setting && SDL_strcmp(debug_setting, "1") == 0;
        if (!SDL_Init(SDL_INIT_VIDEO))
            display_error();
        const char *title = debug_mode ? "Rogue [Debug] - g: Grid | F1: Tiles" : "Rogue";
        window = SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE);
        float aspect = (float)width / height;
        if (!window || !SDL_SetWindowAspectRatio(window, aspect, aspect))
            display_error();
        atexit(close_display);
        if (!SDL_AddEventWatch(repaint_on_expose, NULL))
            display_error();
    }
    if (frame && frame->w == width && frame->h == height)
        return;
    SDL_DestroySurface(frame);
    frame = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_XRGB8888);
    if (!frame)
        display_error();
    if (replay_directory) {
        free(replay_screen);
        size_t cells = (size_t)(width / ASCII_GLYPH_WIDTH) * (height / GLYPH_SIZE);
        replay_screen = malloc(cells * sizeof *replay_screen);
        if (!replay_screen) {
            SDL_SetError("Cannot allocate Rogue text capture");
            display_error();
        }
    }
    pixel_clear();
}

static void record_glyph(int x, int y, uint32_t glyph, int width, uint32_t suffix)
{
    int columns = frame->w / ASCII_GLYPH_WIDTH;
    int column = x / ASCII_GLYPH_WIDTH;
    uint32_t *row = replay_screen + (y / GLYPH_SIZE) * columns;
    int end = column + width / ASCII_GLYPH_WIDTH;

    /* 넓은 글리프의 두 번째 칸에는 문자를 반복해 기록하지 않는다. */
    if (column > 0 && row[column] == 0)
        row[column - 1] = ' ';
    if (end < columns && row[end] == 0)
        row[end] = ' ';
    row[column] = glyph < ' ' ? ' ' : glyph;
    for (int i = column + 1; i < end; ++i)
        row[i] = 0;
    if (suffix && column + 1 < end)
        row[column + 1] = suffix;
}

void pixel_colored_glyph(int x, int y, uint16_t glyph, int width, int invert, uint32_t color)
{
    if (x < 0 || y < 0 || x + width > frame->w || y + GLYPH_SIZE > frame->h)
        return;
    int stride = frame->pitch / sizeof(uint32_t);
    raster_colored_glyph((uint32_t *)frame->pixels + y * stride + x, stride, glyph, width, invert, color);
    if (replay_screen)
        record_glyph(x, y, glyph, width, 0);
}

void pixel_glyph(int x, int y, uint16_t glyph, int width, int invert)
{
    pixel_colored_glyph(x, y, glyph, width, invert, 0);
}

void pixel_tile(int x, int y, const dungeon_visual *visual, int invert, uint32_t color)
{
    if (x < 0 || y < 0 || x + GLYPH_SIZE > frame->w || y + GLYPH_SIZE > frame->h)
        return;
    int stride = frame->pitch / sizeof(uint32_t);
    uint32_t *pixels = (uint32_t *)frame->pixels + y * stride + x;
    raster_tile(pixels, stride, visual, invert, color);
    if (replay_screen)
        record_glyph(x, y, visual->codepoint, GLYPH_SIZE, visual->suffix);
}

void pixel_scaled_glyph(int x, int y, uint16_t glyph, int width, int scale)
{
    int scaled_width = width * scale;
    int scaled_height = GLYPH_SIZE * scale;
    if (x < 0 || y < 0 || x + scaled_width > frame->w || y + scaled_height > frame->h)
        return;

    uint32_t bitmap[GLYPH_SIZE * GLYPH_SIZE];
    raster_glyph(bitmap, GLYPH_SIZE, glyph, width, false);
    int stride = frame->pitch / sizeof(uint32_t);
    uint32_t *pixels = (uint32_t *)frame->pixels + y * stride + x;
    for (int row = 0; row < scaled_height; ++row)
        for (int column = 0; column < scaled_width; ++column)
            pixels[row * stride + column] = bitmap[(row / scale) * GLYPH_SIZE + column / scale];
    if (replay_screen)
        record_glyph(x, y, glyph, scaled_width, 0);
}

void pixel_clear(void)
{
    SDL_FillSurfaceRect(frame, NULL, 0);
    if (replay_screen) {
        int count = (frame->w / ASCII_GLYPH_WIDTH) * (frame->h / GLYPH_SIZE);
        for (int i = 0; i < count; ++i)
            replay_screen[i] = ' ';
    }
}

static void draw_cell_grid(SDL_Surface *screen, SDL_Rect viewport)
{
    Uint32 color = SDL_MapSurfaceRGB(screen, 80, 144, 176);
    for (int x = 0; x < frame->w; x += GLYPH_SIZE) {
        int column = (int)((int64_t)x * viewport.w / frame->w);
        SDL_Rect line = {viewport.x + column, viewport.y, 1, viewport.h};
        SDL_FillSurfaceRect(screen, &line, color);
    }
    for (int y = 0; y < frame->h; y += GLYPH_SIZE) {
        int row = (int)((int64_t)y * viewport.h / frame->h);
        SDL_Rect line = {viewport.x, viewport.y + row, viewport.w, 1};
        SDL_FillSurfaceRect(screen, &line, color);
    }
    SDL_Rect right_edge = {viewport.x + viewport.w - 1, viewport.y, 1, viewport.h};
    SDL_Rect bottom_edge = {viewport.x, viewport.y + viewport.h - 1, viewport.w, 1};
    SDL_FillSurfaceRect(screen, &right_edge, color);
    SDL_FillSurfaceRect(screen, &bottom_edge, color);
}

static SDL_Rect frame_viewport(int width, int height)
{
    SDL_Rect viewport = {0, 0, width, height};
    if ((int64_t)width * frame->h > (int64_t)height * frame->w)
        viewport.w = (int)((int64_t)height * frame->w / frame->h);
    else
        viewport.h = (int)((int64_t)width * frame->h / frame->w);
    viewport.x = (width - viewport.w) / 2;
    viewport.y = (height - viewport.h) / 2;
    return viewport;
}

void pixel_present(void)
{
    if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED)
        return;

    SDL_Surface *screen = SDL_GetWindowSurface(window);
    if (!screen)
        display_error();

    SDL_Rect viewport = frame_viewport(screen->w, screen->h);

    if (viewport.w != screen->w || viewport.h != screen->h)
        SDL_FillSurfaceRect(screen, NULL, SDL_MapSurfaceRGB(screen, 0, 0, 0));
    if (!SDL_BlitSurfaceScaled(frame, NULL, screen, &viewport, SDL_SCALEMODE_NEAREST))
        display_error();
    if (grid_visible)
        draw_cell_grid(screen, viewport);
    if (!SDL_UpdateWindowSurface(window))
        display_error();
}

int pixel_toggle_debug_grid(void)
{
    if (!debug_mode)
        return 0;
    grid_visible = !grid_visible;
    pixel_present();
    return 1;
}

static int movement_key(SDL_Keycode key)
{
    switch (key) {
    case SDLK_LEFT: case SDLK_KP_4: return 'h';
    case SDLK_DOWN: case SDLK_KP_2: return 'j';
    case SDLK_UP: case SDLK_KP_8: return 'k';
    case SDLK_RIGHT: case SDLK_KP_6: return 'l';
    case SDLK_HOME: case SDLK_KP_7: return 'y';
    case SDLK_PAGEUP: case SDLK_KP_9: return 'u';
    case SDLK_END: case SDLK_KP_1: return 'b';
    case SDLK_PAGEDOWN: case SDLK_KP_3: return 'n';
    case SDLK_KP_5: return '.';
    default: return 0;
    }
}

static void write_replay_text(const char *path)
{
    SDL_IOStream *file = SDL_IOFromFile(path, "wb");
    if (!file)
        display_error();
    int columns = frame->w / ASCII_GLYPH_WIDTH;
    int rows = frame->h / GLYPH_SIZE;
    for (int y = 0; y < rows; ++y) {
        const uint32_t *row = replay_screen + y * columns;
        for (int x = 0; x < columns; ++x) {
            if (row[x] == 0)
                continue;
            char utf8[4];
            size_t count = encode_codepoint_utf8(row[x], utf8);
            if (SDL_WriteIO(file, utf8, count) != count)
                display_error();
        }
        if (SDL_WriteIO(file, "\n", 1) != 1)
            display_error();
    }
    if (!SDL_CloseIO(file))
        display_error();
}

static int replay_read_key(void)
{
    char path[4096];
    int length = SDL_snprintf(path, sizeof path, "%s/%05u.txt", replay_directory, replay_step++);
    if (length < 0 || (size_t)length >= sizeof path) {
        SDL_SetError("Rogue replay capture path is too long");
        display_error();
    }
    write_replay_text(path);
    if (replay_images) {
        SDL_memcpy(path + length - 3, "bmp", 3);
        SDL_Surface *screen = SDL_GetWindowSurface(window);
        if (!screen || !SDL_SaveBMP(screen, path))
            display_error();
    }
    if (*replay_keys == 0)
        return PIXEL_CLOSE;
    return *replay_keys++;
}

uint64_t pixel_ticks(void)
{
    return replay_directory ? 0 : SDL_GetTicks();
}

enum { ARROW_REPEAT_DELAY = 225, ARROW_REPEAT_INTERVAL = 90 };
static bool movement_input;
static const SDL_Keycode arrow_keys[] = {SDLK_LEFT, SDLK_DOWN, SDLK_UP, SDLK_RIGHT};
static const char arrow_commands[] = "hjkl";
static uint64_t arrow_order[4], arrow_serial, arrow_repeat_at;

void pixel_movement_input(int enabled)
{
    movement_input = enabled != 0;
}

static int newest_arrow(void)
{
    int newest = -1;
    for (int i = 0; i < 4; ++i)
        if (arrow_order[i] && (newest < 0 || arrow_order[i] > arrow_order[newest]))
            newest = i;
    return newest;
}

static int held_direction(int newest)
{
    int command = arrow_commands[newest];
    int horizontal = arrow_order[0] > arrow_order[3] ? -1 : arrow_order[3] ? 1 : 0;
    int vertical = arrow_order[2] > arrow_order[1] ? -1 : arrow_order[1] ? 1 : 0;
    if (horizontal && vertical)
        return vertical < 0 ? (horizontal < 0 ? 'y' : 'u') : (horizontal < 0 ? 'b' : 'n');
    if (direction_open(command))
        return command;
    int alternative = -1;
    for (int i = 0; i < 4; ++i)
        if (i != newest && arrow_order[i] && direction_open(arrow_commands[i]) &&
            (alternative < 0 || arrow_order[i] > arrow_order[alternative]))
            alternative = i;
    return alternative < 0 ? command : arrow_commands[alternative];
}

static int read_event(int timeout_ms, int *column, int *row)
{
    bool ui = column && row;
    if (replay_directory) {
        int key = replay_read_key();
        if (ui && key >= 28 && key <= 31)
            return UI_LEFT + key - 28;
        if (!ui && key >= 28 && key <= 31)
            return "hjkl"[key - 28];
        return key;
    }
    if (ui && pending_text && *pending_text)
        return decode_utf8(&pending_text);
    uint64_t deadline = timeout_ms >= 0 ? SDL_GetTicks() + (uint64_t)timeout_ms : 0;
    SDL_Event event;
    for (;;) {
        int newest = movement_input ? newest_arrow() : -1;
        if (newest >= 0 && !SDL_PollEvent(&event)) {
            uint64_t now = SDL_GetTicks();
            if (now >= arrow_repeat_at) {
                arrow_repeat_at = now + ARROW_REPEAT_INTERVAL;
                return held_direction(newest);
            }
            if (!SDL_WaitEventTimeout(&event, (int)(arrow_repeat_at - now)))
                continue;
        } else if (newest < 0 && timeout_ms < 0) {
            if (!SDL_WaitEvent(&event))
                display_error();
        } else if (newest < 0) {
            uint64_t now = SDL_GetTicks();
            if (now >= deadline || !SDL_WaitEventTimeout(&event, (int)(deadline - now)))
                return PIXEL_TIMEOUT;
        }
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return PIXEL_CLOSE;
        if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED && frame)
            pixel_present();
        if (ui && event.type == SDL_EVENT_TEXT_INPUT && event.text.text && *event.text.text) {
            SDL_free(text_buffer);
            text_buffer = SDL_strdup(event.text.text);
            if (!text_buffer)
                display_error();
            pending_text = text_buffer;
            return decode_utf8(&pending_text);
        }
        if (ui && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
            int width, height;
            if (!SDL_GetWindowSize(window, &width, &height))
                continue;
            SDL_Rect box = frame_viewport(width, height);
            float x = event.button.x - box.x, y = event.button.y - box.y;
            if (x >= 0 && y >= 0 && x < box.w && y < box.h) {
                *column = (int)(x * frame->w / box.w) / ASCII_GLYPH_WIDTH;
                *row = (int)(y * frame->h / box.h) / GLYPH_SIZE;
                return UI_CLICK;
            }
        }
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST)
            SDL_zeroa(arrow_order);
        if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) {
            for (int i = 0; i < 4; ++i) {
                if (event.key.key != arrow_keys[i])
                    continue;
                int previous = newest_arrow();
                if (event.type == SDL_EVENT_KEY_UP) {
                    arrow_order[i] = 0;
                    int remaining = newest_arrow();
                    if (movement_input && previous == i && remaining >= 0) {
                        arrow_repeat_at = SDL_GetTicks() + ARROW_REPEAT_INTERVAL;
                        return held_direction(remaining);
                    }
                } else if (!event.key.repeat &&
                           !(event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT | SDL_KMOD_ALT))) {
                    arrow_order[i] = ++arrow_serial;
                    arrow_repeat_at = SDL_GetTicks() + ARROW_REPEAT_DELAY;
                    if (movement_input)
                        return held_direction(i);
                }
                break;
            }
        }
        if (event.type != SDL_EVENT_KEY_DOWN)
            continue;
        if (movement_input && event.key.repeat && newest_arrow() >= 0 &&
            (event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT ||
             event.key.key == SDLK_UP || event.key.key == SDLK_DOWN))
            continue;
        SDL_Keymod mod = event.key.mod;
        int move = movement_key(event.key.key);
        if (ui && move && (event.key.key == SDLK_LEFT || event.key.key == SDLK_DOWN ||
                           event.key.key == SDLK_UP || event.key.key == SDLK_RIGHT))
            return UI_LEFT + (move == 'h' ? 0 : move == 'j' ? 1 : move == 'k' ? 2 : 3);
        if (!ui && move) {
            if (move != '.' && (mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT)))
                return move & 31;
            if (move != '.' && (mod & SDL_KMOD_SHIFT))
                return move - 'a' + 'A';
            return move;
        }
        switch (event.key.key) {
        case SDLK_F1:
            if (debug_mode && movement_input && !ui && !event.key.repeat)
                return PIXEL_DEBUG_ROOM;
            continue;
        case SDLK_RETURN: case SDLK_KP_ENTER: return '\n';
        case SDLK_ESCAPE: return 27;
        case SDLK_BACKSPACE: return 8;
        case SDLK_DELETE: return 127;
        case SDLK_TAB:
            if (!event.key.repeat)
                return '\t';
            continue;
        default: break;
        }
        SDL_Keycode key = SDL_GetKeyFromScancode(event.key.scancode, mod, false);
        if (key >= 32 && key <= 126 && (!ui || !SDL_TextInputActive(window) || (mod & SDL_KMOD_CTRL)))
            return mod & SDL_KMOD_CTRL ? (int)(key & 31) : (int)key;
    }
}

int pixel_read_key(int timeout_ms)
{
    return read_event(timeout_ms, NULL, NULL);
}

int pixel_read_ui(int *column, int *row)
{
    return read_event(-1, column, row);
}

void pixel_text_input(int enabled)
{
    pending_text = NULL;
    if (enabled)
        SDL_StartTextInput(window);
    else
        SDL_StopTextInput(window);
}

void pixel_hide(void)
{
    if (window)
        SDL_HideWindow(window);
}

void pixel_show(void)
{
    if (window)
        SDL_ShowWindow(window);
}

void pixel_flush_keys(void)
{
    if (window) {
        SDL_PumpEvents();
        SDL_FlushEvent(SDL_EVENT_KEY_DOWN);
    }
}
