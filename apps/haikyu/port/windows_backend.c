#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "backend.h"

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *frame;
static SDL_Joystick *panel;
static SDL_AudioStream *audio;
static bool frame_ready;

static void open_panel(SDL_JoystickID id)
{
    if (!panel && SDL_GetJoystickVendorForID(id) == 0x0079 && SDL_GetJoystickProductForID(id) == 0x0006)
        panel = SDL_OpenJoystick(id);
}

bool haikyu_port_init(void)
{
    SDL_SetMainReady();
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer("하이큐 배구", HAIKYU_SCREEN_WIDTH, HAIKYU_SCREEN_HEIGHT,
                                     SDL_WINDOW_RESIZABLE, &window, &renderer) ||
        !SDL_SetRenderLogicalPresentation(renderer, HAIKYU_SCREEN_WIDTH, HAIKYU_SCREEN_HEIGHT,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX) ||
        !SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255) ||
        !(frame = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING,
                                    HAIKYU_SCREEN_WIDTH, HAIKYU_SCREEN_HEIGHT))) {
        haikyu_console_warn("SDL video: %s", SDL_GetError());
        haikyu_port_shutdown();
        return false;
    }

    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK)) {
        int count = 0;
        SDL_JoystickID *devices = SDL_GetJoysticks(&count);
        for (int i = 0; devices && i < count && !panel; ++i)
            open_panel(devices[i]);
        SDL_free(devices);
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        const SDL_AudioSpec format = {.format = SDL_AUDIO_S16, .channels = AUDIO_CHANNELS, .freq = AUDIO_SAMPLE_RATE};
        audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, NULL, NULL);
        if (audio && !SDL_ResumeAudioStreamDevice(audio)) {
            SDL_DestroyAudioStream(audio);
            audio = NULL;
        }
    }
    if (!audio)
        haikyu_console_warn("SDL audio: %s", SDL_GetError());
    return true;
}

void haikyu_port_shutdown(void)
{
    if (audio)
        SDL_DestroyAudioStream(audio);
    if (panel)
        SDL_CloseJoystick(panel);
    if (frame)
        SDL_DestroyTexture(frame);
    if (renderer)
        SDL_DestroyRenderer(renderer);
    if (window)
        SDL_DestroyWindow(window);
    SDL_Quit();
}

haikyu_milliseconds haikyu_performance_now(void)
{
    uint64_t ns = SDL_GetTicksNS();
    return ns / SDL_NS_PER_MS * HAIKYU_NUMBER_ONE + ns % SDL_NS_PER_MS * HAIKYU_NUMBER_ONE / SDL_NS_PER_MS;
}

static bool present_texture(void)
{
    return SDL_RenderClear(renderer) && SDL_RenderTexture(renderer, frame, NULL, NULL) && SDL_RenderPresent(renderer);
}

bool haikyu_backend_present(const void *pixels)
{
    if (!SDL_UpdateTexture(frame, NULL, pixels, HAIKYU_SCREEN_WIDTH * HAIKYU_RGB_CHANNELS))
        return false;
    frame_ready = true;
    return present_texture();
}

unsigned haikyu_backend_panel_state(void)
{
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            haikyu_port_stop();
            return 0;
        case SDL_EVENT_JOYSTICK_ADDED:
            open_panel(event.jdevice.which);
            break;
        case SDL_EVENT_JOYSTICK_REMOVED:
            if (panel && SDL_GetJoystickID(panel) == event.jdevice.which) {
                SDL_CloseJoystick(panel);
                panel = NULL;
            }
            break;
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            if (frame_ready)
                present_texture();
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if ((event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT) &&
                SDL_ConvertEventToRenderCoordinates(renderer, &event) &&
                event.button.x >= 0 && event.button.x < HAIKYU_SCREEN_WIDTH &&
                event.button.y >= 0 && event.button.y < HAIKYU_SCREEN_HEIGHT)
                haikyu_port_pointer_down((haikyu_number)(event.button.x * HAIKYU_NUMBER_ONE),
                                         (haikyu_number)(event.button.y * HAIKYU_NUMBER_ONE),
                                         event.button.button == SDL_BUTTON_RIGHT);
            break;
        }
    }
    if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS))
        return 0;

    static const SDL_Scancode keyboard[HAIKYU_PANEL_KEY_COUNT] = {
        [HAIKYU_PANEL_LEFT] = SDL_SCANCODE_LEFT, [HAIKYU_PANEL_RIGHT] = SDL_SCANCODE_RIGHT,
        [HAIKYU_PANEL_UP] = SDL_SCANCODE_UP, [HAIKYU_PANEL_DOWN] = SDL_SCANCODE_DOWN,
        [HAIKYU_PANEL_A] = SDL_SCANCODE_A, [HAIKYU_PANEL_B] = SDL_SCANCODE_B,
        [HAIKYU_PANEL_C] = SDL_SCANCODE_C, [HAIKYU_PANEL_D] = SDL_SCANCODE_D,
        [HAIKYU_PANEL_W] = SDL_SCANCODE_W, [HAIKYU_PANEL_X] = SDL_SCANCODE_X,
        [HAIKYU_PANEL_Y] = SDL_SCANCODE_Y, [HAIKYU_PANEL_Z] = SDL_SCANCODE_Z,
        [HAIKYU_PANEL_M] = SDL_SCANCODE_M, [HAIKYU_PANEL_P] = SDL_SCANCODE_P,
    };
    const bool *keys = SDL_GetKeyboardState(NULL);
    unsigned state = 0;
    for (unsigned key = HAIKYU_PANEL_LEFT; key < HAIKYU_PANEL_KEY_COUNT; ++key)
        if (keys[keyboard[key]])
            state |= HAIKYU_PANEL_BIT(key);
    if (keys[SDL_SCANCODE_ESCAPE])
        state |= HAIKYU_PANEL_BIT(HAIKYU_PANEL_M);
    if (!panel)
        return state;

    static const enum haikyu_panel_key buttons[] = {
        HAIKYU_PANEL_A, HAIKYU_PANEL_B, HAIKYU_PANEL_C, HAIKYU_PANEL_D,
        HAIKYU_PANEL_W, HAIKYU_PANEL_X, HAIKYU_PANEL_Y, HAIKYU_PANEL_Z, HAIKYU_PANEL_M, HAIKYU_PANEL_P,
    };
    for (size_t i = 0; i < sizeof buttons / sizeof *buttons; ++i)
        if (SDL_GetJoystickButton(panel, (int)i))
            state |= HAIKYU_PANEL_BIT(buttons[i]);

    /* ARC-968의 HID 첫 축은 위쪽, 둘째 축은 오른쪽으로 밀면 값이 증가한다. */
    enum { DEADZONE = 12000 };
    int vertical = SDL_GetJoystickAxis(panel, 0);
    int horizontal = SDL_GetJoystickAxis(panel, 1);
    if (horizontal < -DEADZONE) state |= HAIKYU_PANEL_BIT(HAIKYU_PANEL_LEFT);
    if (horizontal > DEADZONE) state |= HAIKYU_PANEL_BIT(HAIKYU_PANEL_RIGHT);
    if (vertical > DEADZONE) state |= HAIKYU_PANEL_BIT(HAIKYU_PANEL_UP);
    if (vertical < -DEADZONE) state |= HAIKYU_PANEL_BIT(HAIKYU_PANEL_DOWN);
    return state;
}

void haikyu_backend_idle(void)
{
    SDL_Delay(1);
}

void haikyu_backend_audio_idle(void)
{
}

bool haikyu_backend_audio_ready(haikyu_milliseconds now)
{
    (void)now;
    if (!audio)
        return false;
    int queued = SDL_GetAudioStreamQueued(audio);
    return queued >= 0 && queued <= AUDIO_BUF_BYTES / 2;
}

void haikyu_backend_audio_write(const int16_t *samples, size_t bytes)
{
    SDL_PutAudioStreamData(audio, samples, (int)bytes);
}
