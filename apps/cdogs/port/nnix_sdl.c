#include "SDL_internal.h"
#include "SDL_audio.h"
#include "SDL_timer.h"
#include "audio/SDL_sysaudio.h"
#include "nnix_backend.h"

enum { MIX_RATIO = 4 };
static SDL_AudioDevice *audio_device;
static Uint64 ticks_start;
static SDL_bool ticks_started;

void cdogs_sdl_pump_audio(void)
{
    SDL_AudioDevice *device = audio_device;
    if (!device || !SDL_AtomicGet(&device->enabled) || !cdogs_nnix_pcm_ready())
        return;

    static Sint16 mixed[AUDIO_BUF_SAMPLES * AUDIO_CHANNELS * MIX_RATIO];
    static Sint16 output[AUDIO_BUF_SAMPLES * AUDIO_CHANNELS];
    if (SDL_AtomicGet(&device->paused))
        SDL_memset(output, 0, sizeof(output));
    else {
        device->callbackspec.callback(device->callbackspec.userdata, (Uint8 *)mixed, sizeof(mixed));
        for (size_t frame = 0; frame < AUDIO_BUF_SAMPLES; ++frame) {
            for (size_t channel = 0; channel < AUDIO_CHANNELS; ++channel) {
                int sum = 0;
                for (size_t subframe = 0; subframe < MIX_RATIO; ++subframe)
                    sum += mixed[(frame * MIX_RATIO + subframe) * AUDIO_CHANNELS + channel];
                output[frame * AUDIO_CHANNELS + channel] = sum / MIX_RATIO;
            }
        }
    }
    cdogs_nnix_submit_pcm(output, AUDIO_BUF_SAMPLES);
}

static int open_audio(SDL_AudioDevice *device, const char *name)
{
    (void)name;
    if (audio_device || device->spec.format != AUDIO_S16SYS ||
        device->spec.channels != AUDIO_CHANNELS ||
        device->spec.freq != AUDIO_SAMPLE_RATE * MIX_RATIO)
        return SDL_SetError("NNIX audio requires signed 16-bit stereo at 44100 Hz");

    device->hidden = (void *)device;
    audio_device = device;
    return 0;
}

static void close_audio(SDL_AudioDevice *device)
{
    if (audio_device == device)
        audio_device = NULL;
}

static SDL_bool init_audio(SDL_AudioDriverImpl *impl)
{
    impl->OpenDevice = open_audio;
    impl->CloseDevice = close_audio;
    impl->OnlyHasDefaultOutputDevice = SDL_TRUE;
    impl->ProvidesOwnCallbackThread = SDL_TRUE;
    return SDL_TRUE;
}

AudioBootStrap DUMMYAUDIO_bootstrap = {
    "dummy", "NNIX audio", init_audio, SDL_TRUE
};

void SDL_TicksInit(void)
{
    if (!ticks_started) {
        ticks_start = cdogs_nnix_time_us();
        ticks_started = SDL_TRUE;
    }
}

void SDL_TicksQuit(void)
{
    ticks_started = SDL_FALSE;
}

Uint64 SDL_GetTicks64(void)
{
    SDL_TicksInit();
    return (cdogs_nnix_time_us() - ticks_start) / 1000;
}

Uint64 SDL_GetPerformanceCounter(void)
{
    return cdogs_nnix_time_us();
}

Uint64 SDL_GetPerformanceFrequency(void)
{
    return 1000000;
}

void SDL_Delay(Uint32 milliseconds)
{
    const Uint64 deadline = cdogs_nnix_time_us() + (Uint64)milliseconds * 1000;
    do {
        cdogs_sdl_pump_audio();
        cdogs_nnix_pump_video();
    } while (cdogs_nnix_time_us() < deadline);
}
