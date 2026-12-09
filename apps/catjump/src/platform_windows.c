#include "platform.h"

#include <stdio.h>

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

enum { PANEL_VENDOR = 0x0079, PANEL_PRODUCT = 0x0006 };
enum { PANEL_BUTTON_A = 0, PANEL_BUTTON_B = 1, PANEL_BUTTON_P = 9, STICK_THRESHOLD = 12000 };

static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Texture* texture;
static SDL_AudioStream* audio;
static SDL_Joystick* panel;
static SDL_Gamepad* gamepad;
static bool frame_ready;
static bool close_requested;
static bool render_failed;

static void refresh_controllers(void)
{
    if (panel && !SDL_JoystickConnected(panel)) {
        SDL_CloseJoystick(panel);
        panel = NULL;
    }
    if (gamepad && !SDL_GamepadConnected(gamepad)) {
        SDL_CloseGamepad(gamepad);
        gamepad = NULL;
    }
    if (panel) return;

    int count;
    SDL_JoystickID* ids = SDL_GetJoysticks(&count);
    for (int i = 0; i < count && !panel; ++i) {
        if (SDL_GetJoystickVendorForID(ids[i]) == PANEL_VENDOR &&
            SDL_GetJoystickProductForID(ids[i]) == PANEL_PRODUCT) {
            panel = SDL_OpenJoystick(ids[i]);
        }
    }
    SDL_free(ids);
    if (panel && gamepad) {
        SDL_CloseGamepad(gamepad);
        gamepad = NULL;
    }
    if (panel || gamepad) return;

    ids = SDL_GetGamepads(&count);
    for (int i = 0; i < count && !gamepad; ++i) gamepad = SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
}

static uint32_t controller_input(void)
{
    uint32_t buttons = 0;
    int vertical = 0;
    if (panel) {
        // 0079:0006 패널은 0번 축이 상하이고 위쪽이 양수다.
        vertical = -SDL_GetJoystickAxis(panel, 0);
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_A)) buttons |= BUTTON_A;
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_B)) buttons |= BUTTON_B;
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_P)) buttons |= BUTTON_P;
    } else if (gamepad) {
        vertical = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY);
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP)) buttons |= STICK_UP;
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN)) buttons |= STICK_DOWN;
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_SOUTH)) buttons |= BUTTON_A;
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_EAST)) buttons |= BUTTON_B;
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_START)) buttons |= BUTTON_P;
    }
    if (vertical < -STICK_THRESHOLD) buttons |= STICK_UP;
    if (vertical > STICK_THRESHOLD) buttons |= STICK_DOWN;
    return buttons;
}

static void report_render_error(void)
{
    fprintf(stderr, "catjump: %s\n", SDL_GetError());
    render_failed = true;
    close_requested = true;
}

static void present_texture(void)
{
    if (!SDL_RenderClear(renderer) || !SDL_RenderTexture(renderer, texture, NULL, NULL) ||
        !SDL_RenderPresent(renderer)) report_render_error();
}

uint64_t platform_clock_us(void)
{
    return SDL_GetTicksNS() / SDL_NS_PER_US;
}

uint32_t platform_poll(void)
{
    SDL_Event event;
    bool controllers_changed = false;
    bool repaint = false;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            close_requested = true;
            break;
        case SDL_EVENT_JOYSTICK_ADDED:
        case SDL_EVENT_JOYSTICK_REMOVED:
        case SDL_EVENT_GAMEPAD_ADDED:
        case SDL_EVENT_GAMEPAD_REMOVED:
            controllers_changed = true;
            break;
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            repaint = true;
            break;
        }
    }
    if (controllers_changed) refresh_controllers();
    if (repaint && frame_ready && !close_requested) present_texture();
    if (close_requested) return WINDOW_CLOSE;
    SDL_Delay(1);
    if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS)) return 0;

    uint32_t buttons = controller_input();
    const bool* keys = SDL_GetKeyboardState(NULL);
    if (keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER]) buttons |= BUTTON_ENTER;
    if (keys[SDL_SCANCODE_SPACE]) buttons |= BUTTON_A;
    if (keys[SDL_SCANCODE_ESCAPE]) buttons |= BUTTON_B;
    if (keys[SDL_SCANCODE_P]) buttons |= BUTTON_P;
    if (keys[SDL_SCANCODE_UP]) buttons |= STICK_UP;
    if (keys[SDL_SCANCODE_DOWN]) buttons |= STICK_DOWN;
    return buttons;
}

bool platform_frame_ready(void)
{
    return true;
}

void platform_present(const uint8_t* pixels)
{
    if (close_requested) return;
    if (!SDL_UpdateTexture(texture, NULL, pixels, FRAME_WIDTH * PIXEL_BYTES)) {
        report_render_error();
        return;
    }
    frame_ready = true;
    present_texture();
}

unsigned platform_audio_period_us(void)
{
    return (unsigned)PCM_BLOCK_FRAMES * MICROSECONDS_PER_SECOND / PCM_RATE;
}

void platform_play_audio(const int16_t* samples, size_t bytes)
{
    if (audio) SDL_PutAudioStreamData(audio, samples, (int)bytes);
}

bool platform_read_record(const char* path, void* data, size_t size)
{
    FILE* file = fopen(path, "rb");
    if (!file) return false;
    const size_t bytes = fread(data, 1, size, file);
    fclose(file);
    return bytes == size;
}

bool platform_write_record(const char* path, const void* data, size_t size)
{
    FILE* file = fopen(path, "wb");
    if (!file) return false;
    const size_t bytes = fwrite(data, 1, size, file);
    const int closed = fclose(file);
    return bytes == size && closed == 0;
}

int main(void)
{
    SDL_SetMainReady();
    int result = 1;
    if (SDL_Init(SDL_INIT_VIDEO) &&
        SDL_CreateWindowAndRenderer(u8"골목 질주", FRAME_WIDTH, FRAME_HEIGHT, SDL_WINDOW_RESIZABLE, &window, &renderer)) {
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING,
                                    FRAME_WIDTH, FRAME_HEIGHT);
        if (texture && SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST) &&
            SDL_SetRenderLogicalPresentation(renderer, FRAME_WIDTH, FRAME_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
            if (SDL_InitSubSystem(SDL_INIT_GAMEPAD)) refresh_controllers();
            if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
                const SDL_AudioSpec spec = {.format = SDL_AUDIO_S16, .channels = PCM_CHANNELS, .freq = PCM_RATE};
                audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
                if (audio) SDL_ResumeAudioStreamDevice(audio);
            }
            game_run();
            result = render_failed ? 1 : 0;
        } else fprintf(stderr, "catjump: %s\n", SDL_GetError());
    } else fprintf(stderr, "catjump: %s\n", SDL_GetError());

    if (audio) SDL_DestroyAudioStream(audio);
    if (panel) SDL_CloseJoystick(panel);
    if (gamepad) SDL_CloseGamepad(gamepad);
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
