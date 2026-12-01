#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "pixel_display.h"
#include "game/ui/glyph_bitmap.h"

static SDL_Window *window;
static SDL_Surface *frame;
static bool debug_mode;
static bool grid_visible;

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
    SDL_Quit();
}

void pixel_begin(int width, int height)
{
    if (!window) {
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
    SDL_FillSurfaceRect(frame, NULL, 0);
}

void pixel_glyph(int x, int y, uint16_t glyph, int width, int invert)
{
    if (x < 0 || y < 0 || x + width > frame->w || y + GLYPH_SIZE > frame->h)
        return;
    int stride = frame->pitch / sizeof(uint32_t);
    raster_glyph((uint32_t *)frame->pixels + y * stride + x, stride, glyph, width, invert);
}

void pixel_clear(void)
{
    SDL_FillSurfaceRect(frame, NULL, 0);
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

int pixel_read_key(void)
{
    SDL_Event event;
    while (SDL_WaitEvent(&event)) {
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
        case SDLK_TAB: return '\t';
        default: break;
        }
        SDL_Keycode key = SDL_GetKeyFromScancode(event.key.scancode, mod, false);
        if (key >= 32 && key <= 126)
            return mod & SDL_KMOD_CTRL ? (int)(key & 31) : (int)key;
    }
    display_error();
    return PIXEL_CLOSE;
}

void pixel_hide(void)
{
    if (window)
        SDL_HideWindow(window);
}

void pixel_flush_keys(void)
{
    if (window) {
        SDL_PumpEvents();
        SDL_FlushEvent(SDL_EVENT_KEY_DOWN);
    }
}
