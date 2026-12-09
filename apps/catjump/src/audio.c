#include "audio.h"

#include "platform.h"

enum {
    MELODY_STEPS = 16, BASS_STEPS = 4, TEMPO_BOOST = 26,
    SECONDS_PER_MINUTE = 60, STEPS_PER_BEAT = 2,
    STEP_UNITS = SECONDS_PER_MINUTE * PCM_RATE,
    LEAD_GAIN = 100, BASS_GAIN = 55, ENVELOPE_DIVISOR = 32,
    EFFECT_FRAMES = PCM_RATE / 14
};

typedef struct {
    int bpm;
    uint16_t lead[MELODY_STEPS];
    uint16_t bass[BASS_STEPS];
} tune_t;

static const tune_t tunes[] = {
    [DAYLIGHT] = {94, {392, 0, 440, 523, 659, 0, 587, 523, 440, 0, 392, 330, 349, 0, 392, 0},
                     {131, 165, 110, 175}},
    [SUNSET] = {84, {330, 0, 392, 440, 523, 0, 494, 440, 392, 0, 330, 294, 262, 0, 330, 0},
                    {110, 131, 98, 131}},
    [NIGHT_FULL] = {76, {294, 0, 349, 0, 440, 392, 349, 0, 262, 0, 330, 0, 349, 330, 294, 0},
                        {147, 110, 131, 147}},
    [DAWN] = {88, {392, 0, 494, 587, 523, 0, 494, 440, 392, 0, 330, 392, 440, 0, 494, 0},
                  {98, 131, 165, 147}}
};

static const tune_t title_tune = {
    108, {523, 659, 784, 659, 587, 698, 880, 0, 784, 659, 587, 523, 440, 494, 523, 0},
    {131, 147, 165, 196}
};

static const tune_t game_over_tune = {
    144, {0, 659, 587, 523, 494, 440, 0, 392, 330, 349, 0, 330, 262, 0, 0, 0},
    {0, 110, 87, 131}
};

typedef struct {
    uint16_t phase, increment;
    int gain;
} voice_t;

static struct {
    voice_t lead, bass;
    unsigned step, step_phase;
    bool started;
} music;

static sound_t effect;
static int effect_frame;
static uint16_t effect_phase;

static uint16_t pitch(unsigned hz)
{
    return (hz << 16) / PCM_RATE;
}

static int triangle(uint16_t* phase, uint16_t increment)
{
    *phase += increment;
    const int ramp = *phase >> 7;
    return (ramp < 256 ? ramp : 511 - ramp) - 128;
}

static void load_notes(const tune_t* tune)
{
    music.lead.increment = pitch(tune->lead[music.step]);
    music.bass.increment = music.step % 2 == 0 ?
        pitch(tune->bass[music.step / (MELODY_STEPS / BASS_STEPS)]) : 0;
}

static int voice_sample(voice_t* voice, int target)
{
    voice->gain += (target > voice->gain) - (target < voice->gain);
    return triangle(&voice->phase, voice->increment) * voice->gain / ENVELOPE_DIVISOR;
}

static int music_sample(const tune_t* tune, unsigned tempo, bool playing, bool loop)
{
    playing = playing && music.step < MELODY_STEPS;
    const int lead = playing && music.lead.increment &&
        music.step_phase < 3 * STEP_UNITS / 4 ? LEAD_GAIN : 0;
    const int bass = playing && music.bass.increment &&
        music.step_phase < STEP_UNITS / 2 ? BASS_GAIN : 0;
    const int sample = voice_sample(&music.lead, lead) + voice_sample(&music.bass, bass);
    if (playing) {
        music.step_phase += tempo;
        if (music.step_phase >= STEP_UNITS) {
            music.step_phase -= STEP_UNITS;
            ++music.step;
            if (loop && music.step == MELODY_STEPS) music.step = 0;
            if (music.step < MELODY_STEPS) load_notes(tune);
        }
    }
    return sample * 6 / 5;
}

void audio_restart(void)
{
    music.lead = (voice_t){0};
    music.bass = (voice_t){0};
    music.step_phase = music.step = 0;
    music.started = false;
}

void audio_effect(sound_t sound)
{
    if (sound == SOUND_NONE) return;
    effect = sound;
    effect_frame = 0;
    effect_phase = 0;
}

static int effect_sample(void)
{
    if (effect == SOUND_NONE) return 0;
    const bool jump = effect == SOUND_JUMP;
    const int start_hz = effect == SOUND_SCORE ? 880 : (jump ? 340 : 170);
    const int sweep_hz = jump ? 320 : -90;
    const int volume = jump ? 2900 : 4200;
    const int hz = start_hz + sweep_hz * effect_frame / EFFECT_FRAMES;
    const int wave = triangle(&effect_phase, pitch(hz));
    const int sample = wave * volume * (EFFECT_FRAMES - effect_frame) / (128 * EFFECT_FRAMES);
    if (++effect_frame == EFFECT_FRAMES) effect = SOUND_NONE;
    return sample;
}

void audio_update(const game_t* game, screen_t screen, uint64_t now)
{
    static uint64_t next_block;
    static unsigned index;
    static screen_t previous_screen;
    // FPGA의 DMA가 읽고 있는 버퍼와 다음에 채울 버퍼를 분리한다.
    static int16_t buffers[2][PCM_BLOCK_FRAMES * PCM_CHANNELS] __attribute__((aligned(32)));
    if (screen != previous_screen && (screen == TITLE || screen == FINISHED)) audio_restart();
    previous_screen = screen;

    const bool playing = screen != PAUSED && music.step < MELODY_STEPS;
    if (!playing && effect == SOUND_NONE && music.lead.gain == 0 && music.bass.gain == 0) return;
    if (now < next_block) return;

    const unsigned period = platform_audio_period_us();
    if (!next_block || now - next_block >= period) next_block = now + period / 4;
    else next_block += period;

    const sky_phase_t phase = game->sky;
    const tune_t* tune = &tunes[phase == NIGHT_CRESCENT ? NIGHT_FULL : phase];
    if (screen == TITLE) tune = &title_tune;
    if (screen == FINISHED) tune = &game_over_tune;
    const int tempo_boost = screen == RUNNING ?
        (game->speed - INITIAL_SPEED) * TEMPO_BOOST / (MAX_SPEED - INITIAL_SPEED) : 0;
    const unsigned tempo = (tune->bpm + tempo_boost) * STEPS_PER_BEAT;
    const bool loop = screen != FINISHED;
    if (playing && !music.started) {
        load_notes(tune);
        music.started = true;
    }
    for (int frame = 0; frame < PCM_BLOCK_FRAMES; ++frame) {
        const int16_t sample = music_sample(tune, tempo, playing, loop) + effect_sample();
        for (int channel = 0; channel < PCM_CHANNELS; ++channel) {
            buffers[index][frame * PCM_CHANNELS + channel] = sample;
        }
    }
    platform_play_audio(buffers[index], sizeof(buffers[0]));
    index ^= 1;
}
