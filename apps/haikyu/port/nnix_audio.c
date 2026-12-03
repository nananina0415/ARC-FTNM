#include <stdlib.h>
#include <string.h>
#include "device/audio.h"
#include "sys.h"
#include "engine.h"
#include "nnix.h"

#define DMA_ALIGNMENT 32
enum { VOICE_COUNT = 8 };
enum node_kind { DESTINATION, BUFFER_SOURCE, GAIN };

struct haikyu_audio_buffer {
    unsigned references;
    size_t samples;
    int16_t *pcm;
};

struct haikyu_audio_node {
    enum node_kind kind;
    unsigned references;
    haikyu_audio_context *context;
    haikyu_audio_node *output;
    haikyu_audio_buffer *buffer;
    haikyu_number gain;
    bool started;
};

struct haikyu_audio_context {
    haikyu_audio_node destination;
    bool resumed;
};

struct haikyu_audio {
    haikyu_pcm_stream *stream;
    int16_t pcm[2 * AUDIO_BUF_SAMPLES * AUDIO_CHANNELS];
    size_t samples, position;
    haikyu_number volume;
    bool loop;
};

struct voice {
    haikyu_audio_context *context;
    haikyu_audio_buffer *buffer;
    size_t position;
    haikyu_number gain;
};

static struct voice voices[VOICE_COUNT];
static haikyu_audio *music;

static void complete(haikyu_completion_callback callback, void *user_data, bool success)
{
    if (callback)
        haikyu_nnix_defer((struct haikyu_nnix_job){
            .kind = HAIKYU_JOB_COMPLETE, .callback.complete = callback, .user_data = user_data, .success = success,
        });
}

static haikyu_number clamp_gain(haikyu_number gain)
{
    if (gain < 0)
        return 0;
    return gain > HAIKYU_NUMBER_ONE ? HAIKYU_NUMBER_ONE : gain;
}

static haikyu_audio_buffer *retain_buffer(haikyu_audio_buffer *buffer)
{
    if (buffer)
        ++buffer->references;
    return buffer;
}

void haikyu_audio_buffer_destroy(haikyu_audio_buffer *buffer)
{
    if (buffer && --buffer->references == 0) {
        free(buffer->pcm);
        free(buffer);
    }
}

static void free_voice(struct voice *voice)
{
    haikyu_audio_buffer_destroy(voice->buffer);
    voice->buffer = NULL;
}

haikyu_audio_context *haikyu_audio_context_create(void)
{
    haikyu_audio_context *context = malloc(sizeof *context);
    if (context) {
        *context = (haikyu_audio_context){.destination = {
            .kind = DESTINATION, .context = context, .gain = HAIKYU_NUMBER_ONE,
        }};
    }
    return context;
}

void haikyu_audio_context_destroy(haikyu_audio_context *context)
{
    for (size_t i = 0; i < VOICE_COUNT; ++i)
        if (voices[i].buffer && voices[i].context == context)
            free_voice(&voices[i]);
    free(context);
}

void haikyu_audio_context_resume(haikyu_audio_context *context, haikyu_completion_callback callback, void *user_data)
{
    context->resumed = true;
    complete(callback, user_data, true);
}

void haikyu_audio_context_decode_audio_data(haikyu_audio_context *context, haikyu_array_buffer *data,
                                            haikyu_audio_buffer_callback callback, void *user_data)
{
    (void)context;
    size_t samples = 0;
    const int16_t *pcm = haikyu_nnix_pcm_samples(data, &samples);
    haikyu_audio_buffer *buffer = pcm && samples ? malloc(sizeof *buffer) : NULL;
    if (buffer) {
        *buffer = (haikyu_audio_buffer){.references = 1, .samples = samples, .pcm = malloc(samples * sizeof *pcm)};
        if (buffer->pcm)
            memcpy(buffer->pcm, pcm, samples * sizeof *pcm);
        else {
            free(buffer);
            buffer = NULL;
        }
    }
    haikyu_nnix_defer((struct haikyu_nnix_job){
        .kind = HAIKYU_JOB_AUDIO, .callback.audio = callback, .result = buffer, .user_data = user_data,
    });
}

size_t haikyu_audio_buffer_get_length(const haikyu_audio_buffer *buffer) { return buffer->samples / AUDIO_CHANNELS; }

haikyu_audio_node *haikyu_audio_context_get_destination(haikyu_audio_context *context)
{
    return &context->destination;
}

static haikyu_audio_node *make_node(haikyu_audio_context *context, enum node_kind kind)
{
    haikyu_audio_node *node = malloc(sizeof *node);
    if (node)
        *node = (haikyu_audio_node){.kind = kind, .references = 1, .context = context, .gain = HAIKYU_NUMBER_ONE};
    return node;
}

haikyu_audio_node *haikyu_audio_context_create_buffer_source(haikyu_audio_context *context)
{
    return make_node(context, BUFFER_SOURCE);
}

haikyu_audio_node *haikyu_audio_context_create_gain(haikyu_audio_context *context)
{
    return make_node(context, GAIN);
}

void haikyu_audio_node_destroy(haikyu_audio_node *node)
{
    if (node && node->kind != DESTINATION && --node->references == 0) {
        haikyu_audio_node_destroy(node->output);
        haikyu_audio_buffer_destroy(node->buffer);
        free(node);
    }
}

haikyu_audio_node *haikyu_audio_node_connect(haikyu_audio_node *node, haikyu_audio_node *destination)
{
    if (!destination || node->context != destination->context || node->kind == DESTINATION ||
        (destination->kind != DESTINATION && !(node->kind == BUFFER_SOURCE && destination->kind == GAIN)))
        return NULL;
    if (destination->kind != DESTINATION)
        ++destination->references;
    haikyu_audio_node_destroy(node->output);
    node->output = destination;
    return destination;
}

void haikyu_audio_gain_set_value(haikyu_audio_node *gain, haikyu_number value)
{
    gain->gain = clamp_gain(value);
}

void haikyu_audio_buffer_source_set_buffer(haikyu_audio_node *source, haikyu_audio_buffer *buffer)
{
    haikyu_audio_buffer *retained = retain_buffer(buffer);
    haikyu_audio_buffer_destroy(source->buffer);
    source->buffer = retained;
}

void haikyu_audio_buffer_source_start(haikyu_audio_node *source)
{
    if (source->started || !source->context->resumed || !source->buffer || !source->output)
        return;
    haikyu_audio_node *target = source->output;
    haikyu_number gain = HAIKYU_NUMBER_ONE;
    if (target->kind == GAIN) {
        gain = target->gain;
        target = target->output;
    }
    if (!target || target->kind != DESTINATION)
        return;

    source->started = true;
    for (size_t i = 0; i < VOICE_COUNT; ++i) {
        if (!voices[i].buffer) {
            voices[i] = (struct voice){.context = source->context, .buffer = retain_buffer(source->buffer), .gain = gain};
            return;
        }
    }
}

haikyu_audio *haikyu_audio_create(const char *url)
{
    haikyu_pcm_stream *stream = haikyu_nnix_pcm_open(url);
    haikyu_audio *audio = stream ? malloc(sizeof *audio) : NULL;
    if (audio) {
        audio->stream = stream;
        audio->position = 0;
        audio->volume = HAIKYU_NUMBER_ONE;
        audio->loop = false;
        audio->samples = haikyu_nnix_pcm_read(stream, audio->pcm, sizeof audio->pcm / sizeof *audio->pcm);
        if (!audio->samples) {
            haikyu_audio_destroy(audio);
            return NULL;
        }
    } else {
        haikyu_nnix_pcm_close(stream);
    }
    return audio;
}

void haikyu_audio_pause(haikyu_audio *audio)
{
    if (music == audio)
        music = NULL;
}

void haikyu_audio_destroy(haikyu_audio *audio)
{
    haikyu_audio_pause(audio);
    haikyu_nnix_pcm_close(audio->stream);
    free(audio);
}

void haikyu_audio_set_loop(haikyu_audio *audio, bool loop) { audio->loop = loop; }
void haikyu_audio_set_volume(haikyu_audio *audio, haikyu_number volume) { audio->volume = clamp_gain(volume); }

void haikyu_audio_play(haikyu_audio *audio, haikyu_completion_callback callback, void *user_data)
{
    if (audio) {
        if (!audio->samples && haikyu_nnix_pcm_rewind(audio->stream)) {
            audio->position = 0;
            audio->samples = haikyu_nnix_pcm_read(audio->stream, audio->pcm, sizeof audio->pcm / sizeof *audio->pcm);
        }
        if (audio->samples)
            music = audio;
    }
    complete(callback, user_data, audio && audio->samples);
}

static int16_t mix_sample(void)
{
    int value = 0;
    if (music) {
        if (music->position == music->samples) {
            size_t capacity = sizeof music->pcm / sizeof *music->pcm;
            music->position = 0;
            music->samples = haikyu_nnix_pcm_read(music->stream, music->pcm, capacity);
            if (!music->samples && music->loop && haikyu_nnix_pcm_rewind(music->stream))
                music->samples = haikyu_nnix_pcm_read(music->stream, music->pcm, capacity);
            if (!music->samples)
                music = NULL;
        }
        if (music)
            value = haikyu_multiply(music->pcm[music->position++], music->volume);
    }
    for (size_t i = 0; i < VOICE_COUNT; ++i) {
        struct voice *voice = &voices[i];
        if (!voice->buffer)
            continue;
        value += haikyu_multiply(voice->buffer->pcm[voice->position++], voice->gain);
        if (voice->position == voice->buffer->samples)
            free_voice(voice);
    }
    if (value > INT16_MAX)
        return INT16_MAX;
    return value < INT16_MIN ? INT16_MIN : value;
}

void haikyu_nnix_audio_update(haikyu_milliseconds now)
{
    static int16_t blocks[2][AUDIO_BUF_SAMPLES * AUDIO_CHANNELS] __attribute__((aligned(DMA_ALIGNMENT)));
    static unsigned slot;
    static haikyu_milliseconds deadline;
    if (now < deadline)
        return;
    bool active = music != NULL;
    for (size_t i = 0; i < VOICE_COUNT && !active; ++i)
        active = voices[i].buffer != NULL;
    if (!active) {
        deadline = 0;
        return;
    }
    /* HDMI 25.2 MHz의 572 화소마다 오디오 틱이 오며, PCM 한 프레임은 네 틱을 쓴다. */
    enum { PIXEL_CLOCK_HZ = 25200000, PIXELS_PER_TICK = 572, TICKS_PER_FRAME = 4 };
    const haikyu_milliseconds period =
        (uint64_t)AUDIO_BUF_SAMPLES * PIXELS_PER_TICK * TICKS_PER_FRAME *
        HAIKYU_MILLISECONDS_PER_SECOND * HAIKYU_NUMBER_ONE / PIXEL_CLOCK_HZ;
    deadline = !deadline || now - deadline >= period ? now + period / 4 : deadline + period;
    for (size_t i = 0; i < AUDIO_BUF_SAMPLES * AUDIO_CHANNELS; ++i)
        blocks[slot][i] = mix_sample();
    sys_audio_write(blocks[slot], sizeof blocks[slot]);
    slot ^= 1;
}
