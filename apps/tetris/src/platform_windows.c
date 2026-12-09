#include "platform.h"

#include <stdio.h>
#include <windows.h>
#include <mmsystem.h>

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

enum { PANEL_VENDOR = 0x0079, PANEL_PRODUCT = 0x0006, DEADZONE = 12000 };
enum {
    PANEL_BUTTON_A = 0, PANEL_BUTTON_B = 1, PANEL_BUTTON_C = 2, PANEL_BUTTON_D = 3,
    PANEL_BUTTON_W = 4, PANEL_BUTTON_X = 5, PANEL_BUTTON_Y = 6, PANEL_BUTTON_Z = 7, PANEL_BUTTON_P = 9
};

static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Texture* texture;
static SDL_Joystick* panel;
static SDL_Gamepad* gamepad;
static HMIDIOUT midi_output;
static bool frame_ready;
static bool close_requested;
static bool render_failed;
static bool entering_name;
static bool composing_name;
static bool ime_enter;

bool platform_midi_open(void)
{
    return midiOutOpen(&midi_output, MIDI_MAPPER, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR;
}

void platform_midi_send(uint32_t message)
{
    midiOutShortMsg(midi_output, message);
}

void platform_midi_close(void)
{
    midiOutReset(midi_output);
    midiOutClose(midi_output);
}

static void refresh_controller(void)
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

    int count = 0;
    SDL_JoystickID* ids = SDL_GetJoysticks(&count);
    for (int i = 0; i < count && !panel; ++i) {
        if (SDL_GetJoystickVendorForID(ids[i]) == PANEL_VENDOR &&
            SDL_GetJoystickProductForID(ids[i]) == PANEL_PRODUCT) panel = SDL_OpenJoystick(ids[i]);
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

static int axis_direction(int value)
{
    return (value > DEADZONE) - (value < -DEADZONE);
}

static controls_t controller_input(void)
{
    controls_t input = {0};
    if (panel) {
        // 0079:0006 패널은 SDL의 0번 축이 위아래이고, 위쪽이 양수다.
        input.x = axis_direction(SDL_GetJoystickAxis(panel, 1));
        input.y = -axis_direction(SDL_GetJoystickAxis(panel, 0));
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_A)) input.buttons |= BUTTON_A;
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_B)) input.buttons |= BUTTON_B;
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_C)) input.buttons |= BUTTON_C;
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_D)) input.buttons |= BUTTON_D;
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_W)) input.buttons |= BUTTON_W;
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_X)) input.buttons |= BUTTON_X;
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_Y)) input.buttons |= BUTTON_Y;
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_Z)) input.buttons |= BUTTON_Z;
        if (SDL_GetJoystickButton(panel, PANEL_BUTTON_P)) input.buttons |= BUTTON_P;
    } else if (gamepad) {
        const int dpad_x = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) -
                           SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
        const int dpad_y = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) -
                           SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP);
        input.x = dpad_x;
        input.y = dpad_y;
        if (!dpad_x && !dpad_y) {
            const int x = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX);
            const int y = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY);
            input.x = axis_direction(x);
            input.y = axis_direction(y);
        }
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_SOUTH)) input.buttons |= BUTTON_A;
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_EAST)) input.buttons |= BUTTON_B;
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_WEST)) input.buttons |= BUTTON_C;
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_NORTH)) input.buttons |= BUTTON_D;
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) input.buttons |= BUTTON_W;
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) input.buttons |= BUTTON_X;
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_START)) input.buttons |= BUTTON_P;
    }
    return input;
}

static void present_texture(void)
{
    if (!SDL_RenderClear(renderer) || !SDL_RenderTexture(renderer, texture, NULL, NULL) ||
        !SDL_RenderPresent(renderer)) {
        fprintf(stderr, "tetris: %s\n", SDL_GetError());
        render_failed = true;
        close_requested = true;
    }
}

uint64_t platform_clock_us(void)
{
    return SDL_GetTicksNS() / SDL_NS_PER_US;
}

void platform_name_entry(bool enabled)
{
    entering_name = enabled;
    composing_name = false;
    ime_enter = false;
    if (enabled) SDL_StartTextInput(window);
    else SDL_StopTextInput(window);
}

controls_t platform_poll(void)
{
    SDL_Event event;
    bool controllers_changed = false;
    bool repaint = false;
    bool had_composition = composing_name;
    char text[INPUT_TEXT_BYTES] = "";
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
        case SDL_EVENT_TEXT_EDITING:
            if (entering_name) {
                composing_name = event.edit.text && event.edit.text[0] != '\0';
                had_composition |= composing_name;
            }
            break;
        case SDL_EVENT_TEXT_INPUT:
            if (entering_name) SDL_strlcat(text, event.text.text, sizeof text);
            break;
        }
    }
    if (controllers_changed) refresh_controller();
    if (repaint && frame_ready && !close_requested) present_texture();

    SDL_Delay(1);
    if (close_requested || !(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS)) {
        return (controls_t){.close_requested = close_requested};
    }

    controls_t input = controller_input();
    SDL_strlcpy(input.text, text, sizeof input.text);
    const bool* keys = SDL_GetKeyboardState(NULL);
    const int x = keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT];
    const int y = keys[SDL_SCANCODE_DOWN] - keys[SDL_SCANCODE_UP];
    if (x || y) {
        input.x = x;
        input.y = y;
    }
    if (keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER]) {
        ime_enter |= had_composition;
        if (!ime_enter) input.buttons |= entering_name ? BUTTON_A | BUTTON_W : BUTTON_A;
    } else {
        ime_enter = false;
    }
    if (keys[SDL_SCANCODE_ESCAPE]) input.buttons |= entering_name ? BUTTON_B | BUTTON_X : BUTTON_B;
    if (entering_name) {
        if (!had_composition && keys[SDL_SCANCODE_BACKSPACE]) input.buttons |= BUTTON_B;
        if (keys[SDL_SCANCODE_TAB]) input.buttons |= BUTTON_A;
    } else {
        if (keys[SDL_SCANCODE_A]) input.buttons |= BUTTON_A;
        if (keys[SDL_SCANCODE_Z]) input.buttons |= BUTTON_B;
        if (keys[SDL_SCANCODE_C]) input.buttons |= BUTTON_C;
        if (keys[SDL_SCANCODE_D]) input.buttons |= BUTTON_D;
        if (keys[SDL_SCANCODE_W]) input.buttons |= BUTTON_W;
        if (keys[SDL_SCANCODE_X]) input.buttons |= BUTTON_X;
        if (keys[SDL_SCANCODE_Y]) input.buttons |= BUTTON_Y;
    }
    if (keys[SDL_SCANCODE_P]) input.buttons |= BUTTON_P;
    return input;
}

void platform_present(const uint8_t* pixels)
{
    if (close_requested) return;
    frame_ready = SDL_UpdateTexture(texture, NULL, pixels, FRAME_WIDTH * PIXEL_BYTES);
    if (!frame_ready) {
        fprintf(stderr, "tetris: %s\n", SDL_GetError());
        render_failed = true;
        close_requested = true;
        return;
    }
    present_texture();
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
    // 두 실행이 같은 순위 파일을 동시에 갱신하지 않도록 실행 디렉터리를 잠근다.
    const HANDLE record_lock = CreateFileW(L".tetris.lock", GENERIC_READ | GENERIC_WRITE, 0, NULL,
                                           OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (record_lock == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "tetris: Cannot lock records (Windows error %lu).\n", (unsigned long)GetLastError());
        return 1;
    }

    SDL_SetMainReady();
    int result = 1;
    if (SDL_Init(SDL_INIT_VIDEO) &&
        SDL_CreateWindowAndRenderer("낙하 블록", FRAME_WIDTH, FRAME_HEIGHT, SDL_WINDOW_RESIZABLE, &window, &renderer)) {
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING,
                                    FRAME_WIDTH, FRAME_HEIGHT);
        if (texture && SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST) &&
            SDL_SetRenderLogicalPresentation(renderer, FRAME_WIDTH, FRAME_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
            if (SDL_InitSubSystem(SDL_INIT_GAMEPAD)) refresh_controller();
            game_run();
            result = render_failed ? 1 : 0;
        } else fprintf(stderr, "tetris: %s\n", SDL_GetError());
    } else fprintf(stderr, "tetris: %s\n", SDL_GetError());

    if (panel) SDL_CloseJoystick(panel);
    if (gamepad) SDL_CloseGamepad(gamepad);
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    CloseHandle(record_lock);
    return result;
}
