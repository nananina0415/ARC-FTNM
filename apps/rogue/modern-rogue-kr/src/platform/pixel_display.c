#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "pixel_display.h"
#include "game/ui/glyph_bitmap.h"

static SDL_Window *window;
static SDL_Surface *frame;
static bool debug_mode;
static bool grid_visible;
static const unsigned char *replay_keys;
static const char *replay_directory;
static unsigned replay_step;
static bool replay_images;
static uint16_t *replay_screen;

static void display_error(void)
{
    fprintf(stderr, "Rogue display: %s\n", SDL_GetError());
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
        const char *title = debug_mode ? "Rogue [Debug] - g: Grid" : "Rogue";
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

static void record_glyph(int x, int y, uint16_t glyph, int width)
{
    int columns = frame->w / ASCII_GLYPH_WIDTH;
    int column = x / ASCII_GLYPH_WIDTH;
    uint16_t *row = replay_screen + (y / GLYPH_SIZE) * columns;
    int end = column + width / ASCII_GLYPH_WIDTH;

    /* 넓은 글리프의 두 번째 칸에는 문자를 반복해 기록하지 않는다. */
    if (column > 0 && row[column] == 0)
        row[column - 1] = ' ';
    if (end < columns && row[end] == 0)
        row[end] = ' ';
    row[column] = glyph < ' ' ? ' ' : glyph;
    for (int i = column + 1; i < end; ++i)
        row[i] = 0;
}

void pixel_glyph(int x, int y, uint16_t glyph, int width, int invert)
{
    if (x < 0 || y < 0 || x + width > frame->w || y + GLYPH_SIZE > frame->h)
        return;
    int stride = frame->pitch / sizeof(uint32_t);
    raster_glyph((uint32_t *)frame->pixels + y * stride + x, stride, glyph, width, invert);
    if (replay_screen)
        record_glyph(x, y, glyph, width);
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

void pixel_present(void)
{
    if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED)
        return;

    SDL_Surface *screen = SDL_GetWindowSurface(window);
    if (!screen)
        display_error();

    SDL_Rect viewport = {0, 0, screen->w, screen->h};
    if ((int64_t)screen->w * frame->h > (int64_t)screen->h * frame->w)
        viewport.w = (int)((int64_t)screen->h * frame->w / frame->h);
    else
        viewport.h = (int)((int64_t)screen->w * frame->h / frame->w);
    viewport.x = (screen->w - viewport.w) / 2;
    viewport.y = (screen->h - viewport.h) / 2;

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
        const uint16_t *row = replay_screen + y * columns;
        for (int x = 0; x < columns; ++x) {
            if (row[x] == 0)
                continue;
            char utf8[4];
            size_t count = (size_t)(SDL_UCS4ToUTF8(row[x], utf8) - utf8);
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

int pixel_read_key(int timeout_ms)
{
    if (replay_directory)
        return replay_read_key();

    uint64_t deadline = timeout_ms >= 0 ? SDL_GetTicks() + (uint64_t)timeout_ms : 0;
    SDL_Event event;
    for (;;) {
        if (timeout_ms < 0) {
            if (!SDL_WaitEvent(&event))
                display_error();
        } else {
            uint64_t now = SDL_GetTicks();
            if (now >= deadline || !SDL_WaitEventTimeout(&event, (int)(deadline - now)))
                return PIXEL_TIMEOUT;
        }
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return PIXEL_CLOSE;
        if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED && frame)
            pixel_present();
        if (event.type != SDL_EVENT_KEY_DOWN)
            continue;
        SDL_Keymod mod = event.key.mod;
        int move = movement_key(event.key.key);
        if (move)
            return move != '.' && (mod & (SDL_KMOD_CTRL | SDL_KMOD_SHIFT | SDL_KMOD_ALT)) ? move & 31 : move;
        switch (event.key.key) {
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
        if (key >= 32 && key <= 126)
            return mod & SDL_KMOD_CTRL ? (int)(key & 31) : (int)key;
    }
}

void pixel_hide(void)
{
    if (window)
        SDL_HideWindow(window);
}

void pixel_restart_game(const char *executable, const char *language)
{
    if (!executable || !*executable)
        return;
    const char *args[] = {executable, NULL};
    SDL_Environment *environment = SDL_CreateEnvironment(true);
    SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_Process *child = NULL;
    if (environment && properties &&
        SDL_SetEnvironmentVariable(environment, "ROGUE_LANG", language, true) &&
        SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, args) &&
        SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, environment) &&
        SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_INHERITED)) {
        char step[32];
        SDL_snprintf(step, sizeof step, "%u", replay_step);
        if (!replay_directory ||
            (SDL_SetEnvironmentVariable(environment, "ROGUE_REPLAY_KEYS", (const char *)replay_keys, true) &&
             SDL_SetEnvironmentVariable(environment, "ROGUE_REPLAY_STEP", step, true)))
            child = SDL_CreateProcessWithProperties(properties);
    }
    SDL_DestroyProperties(properties);
    SDL_DestroyEnvironment(environment);
    if (child) {
        pixel_hide();
        int exit_code = EXIT_FAILURE;
        SDL_WaitProcess(child, true, &exit_code);
        SDL_DestroyProcess(child);
        exit(exit_code);
    }
}

void pixel_flush_keys(void)
{
    if (window) {
        SDL_PumpEvents();
        SDL_FlushEvent(SDL_EVENT_KEY_DOWN);
    }
}
