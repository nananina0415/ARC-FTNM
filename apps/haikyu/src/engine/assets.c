#include <stdlib.h>
#include <string.h>
#include "assets.h"

struct bitmap_request {
    haikyu_image_bitmap_callback callback;
    void *user_data;
    haikyu_response *response;
    haikyu_blob *blob;
    haikyu_html_image *element;
};

static void bitmap_done(haikyu_image_bitmap *bitmap, void *user_data)
{
    struct bitmap_request *request = user_data;
    if (request->response)
        haikyu_response_destroy(request->response);
    if (request->blob)
        haikyu_blob_destroy(request->blob);
    if (request->element)
        haikyu_html_image_destroy(request->element);
    haikyu_image_bitmap_callback callback = request->callback;
    void *result_data = request->user_data;
    free(request);
    callback(bitmap, result_data);
}

static void bitmap_blob_ready(haikyu_blob *blob, void *user_data)
{
    struct bitmap_request *request = user_data;
    if (!blob) {
        bitmap_done(NULL, request);
        return;
    }
    request->blob = blob;
    haikyu_create_image_bitmap((struct haikyu_image_source){.kind = HAIKYU_IMAGE_BLOB, .value.blob = blob},
                               bitmap_done, request);
}

static void bitmap_response_ready(haikyu_response *response, void *user_data)
{
    struct bitmap_request *request = user_data;
    request->response = response;
    if (!response || !haikyu_response_is_ok(response)) {
        bitmap_done(NULL, request);
        return;
    }
    haikyu_response_blob(response, bitmap_blob_ready, request);
}

static void bitmap_element_ready(struct haikyu_event *event, void *user_data)
{
    struct bitmap_request *request = user_data;
    if (event->type != HAIKYU_LOAD) {
        bitmap_done(NULL, request);
        return;
    }
    haikyu_create_image_bitmap((struct haikyu_image_source){
        .kind = HAIKYU_IMAGE_ELEMENT, .value.element = request->element,
    }, bitmap_done, request);
}

bool haikyu_load_bitmap(const char *url, haikyu_image_bitmap_callback callback, void *user_data)
{
    if (!url || !callback)
        return false;
    struct bitmap_request *request = malloc(sizeof *request);
    if (!request)
        return false;
    *request = (struct bitmap_request){.callback = callback, .user_data = user_data};
    size_t length = strlen(url);
    const char svg_suffix[] = ".svg";
    if (length >= sizeof svg_suffix - 1 && strcmp(url + length - (sizeof svg_suffix - 1), svg_suffix) == 0) {
        request->element = haikyu_html_image_create();
        if (!request->element) {
            free(request);
            return false;
        }
        haikyu_html_image_set_onload(request->element, bitmap_element_ready, request);
        haikyu_html_image_set_onerror(request->element, bitmap_element_ready, request);
        haikyu_html_image_set_src(request->element, url);
    } else {
        haikyu_fetch(url, bitmap_response_ready, request);
    }
    return true;
}

struct sound_request {
    haikyu_audio_context *context;
    haikyu_audio_buffer_callback callback;
    void *user_data;
    haikyu_response *response;
    haikyu_array_buffer *data;
};

static void sound_done(haikyu_audio_buffer *buffer, void *user_data)
{
    struct sound_request *request = user_data;
    if (request->response)
        haikyu_response_destroy(request->response);
    if (request->data)
        haikyu_array_buffer_destroy(request->data);
    haikyu_audio_buffer_callback callback = request->callback;
    void *result_data = request->user_data;
    free(request);
    callback(buffer, result_data);
}

static void sound_data_ready(haikyu_array_buffer *data, void *user_data)
{
    struct sound_request *request = user_data;
    if (!data) {
        sound_done(NULL, request);
        return;
    }
    request->data = data;
    haikyu_audio_context_decode_audio_data(request->context, data, sound_done, request);
}

static void sound_response_ready(haikyu_response *response, void *user_data)
{
    struct sound_request *request = user_data;
    request->response = response;
    if (!response || !haikyu_response_is_ok(response)) {
        sound_done(NULL, request);
        return;
    }
    haikyu_response_array_buffer(response, sound_data_ready, request);
}

bool haikyu_load_sound(haikyu_audio_context *context, const char *url,
                       haikyu_audio_buffer_callback callback, void *user_data)
{
    if (!context || !url || !callback)
        return false;
    struct sound_request *request = malloc(sizeof *request);
    if (!request)
        return false;
    *request = (struct sound_request){.context = context, .callback = callback, .user_data = user_data};
    haikyu_fetch(url, sound_response_ready, request);
    return true;
}

bool haikyu_sprite_frame_at(const haikyu_image_bitmap *image, unsigned width, unsigned height,
                            size_t index, struct haikyu_sprite_frame *frame)
{
    if (!image || !width || !height)
        return false;
    struct haikyu_size size = haikyu_image_bitmap_get_size(image);
    if (size.width > INT32_MAX / HAIKYU_NUMBER_ONE || size.height > INT32_MAX / HAIKYU_NUMBER_ONE)
        return false;
    unsigned columns = size.width / width;
    if (!columns || index / columns >= size.height / height)
        return false;
    *frame = (struct haikyu_sprite_frame){
        .image = image,
        .source = {
            (index % columns) * width * HAIKYU_NUMBER_ONE,
            (index / columns) * height * HAIKYU_NUMBER_ONE,
            width * HAIKYU_NUMBER_ONE, height * HAIKYU_NUMBER_ONE,
        },
    };
    return true;
}

bool haikyu_effector_init(struct haikyu_effector *effector)
{
    haikyu_audio_context *context = haikyu_audio_context_create();
    haikyu_audio_node *gain = context ? haikyu_audio_context_create_gain(context) : NULL;
    if (gain) {
        haikyu_audio_node_connect(gain, haikyu_audio_context_get_destination(context));
    } else if (context) {
        haikyu_audio_context_destroy(context);
        context = NULL;
    }
    *effector = (struct haikyu_effector){
        .context = context, .sound_gain = gain, .music_volume = HAIKYU_NUMBER_ONE, .sound_volume = HAIKYU_NUMBER_ONE,
    };
    return context != NULL;
}

static void stop_music(struct haikyu_effector *effector)
{
    if (effector->music) {
        haikyu_audio_pause(effector->music);
        haikyu_audio_destroy(effector->music);
        effector->music = NULL;
    }
}

static void start_music(struct haikyu_effector *effector)
{
    if (!effector->resumed || !effector->music_volume || !effector->music_url)
        return;
    effector->music = haikyu_audio_create(effector->music_url);
    if (effector->music) {
        haikyu_audio_set_loop(effector->music, true);
        haikyu_audio_set_volume(effector->music, effector->music_volume);
        haikyu_audio_play(effector->music, NULL, NULL);
    }
}

void haikyu_effector_resume(struct haikyu_effector *effector)
{
    if (effector->resumed || !effector->context)
        return;
    effector->resumed = true;
    haikyu_audio_context_resume(effector->context, NULL, NULL);
    start_music(effector);
}

void haikyu_effector_destroy(struct haikyu_effector *effector)
{
    stop_music(effector);
    if (effector->sound_gain)
        haikyu_audio_node_destroy(effector->sound_gain);
    if (effector->context)
        haikyu_audio_context_destroy(effector->context);
    *effector = (struct haikyu_effector){0};
}

static haikyu_number clamp_volume(haikyu_number volume)
{
    return volume < 0 ? 0 : volume > HAIKYU_NUMBER_ONE ? HAIKYU_NUMBER_ONE : volume;
}

void haikyu_effector_set_sound_volume(struct haikyu_effector *effector, haikyu_number volume)
{
    effector->sound_volume = clamp_volume(volume);
    if (effector->sound_gain)
        haikyu_audio_gain_set_value(effector->sound_gain, effector->sound_volume);
}

void haikyu_effector_set_music_volume(struct haikyu_effector *effector, haikyu_number volume)
{
    volume = clamp_volume(volume);
    if (effector->music_volume == volume)
        return;
    effector->music_volume = volume;
    if (!volume)
        stop_music(effector);
    else if (effector->music)
        haikyu_audio_set_volume(effector->music, volume);
    else
        start_music(effector);
}

void haikyu_effector_play_sound(const struct haikyu_effector *effector, haikyu_audio_buffer *buffer, haikyu_number gain)
{
    if (!effector->resumed || !effector->sound_volume || !buffer)
        return;
    haikyu_audio_node *source = haikyu_audio_context_create_buffer_source(effector->context);
    if (!source)
        return;
    haikyu_audio_node *destination = effector->sound_gain;
    haikyu_audio_node *cue_gain = gain == HAIKYU_NUMBER_ONE ? NULL : haikyu_audio_context_create_gain(effector->context);
    if (cue_gain) {
        haikyu_audio_gain_set_value(cue_gain, gain);
        haikyu_audio_node_connect(cue_gain, destination);
        destination = cue_gain;
    }
    haikyu_audio_buffer_source_set_buffer(source, buffer);
    haikyu_audio_node_connect(source, destination);
    haikyu_audio_buffer_source_start(source);
    haikyu_audio_node_destroy(source);
    if (cue_gain)
        haikyu_audio_node_destroy(cue_gain);
}

void haikyu_effector_play_music(struct haikyu_effector *effector, const char *url)
{
    stop_music(effector);
    effector->music_url = url;
    start_music(effector);
}

void haikyu_effector_stop_music(struct haikyu_effector *effector)
{
    haikyu_effector_play_music(effector, NULL);
}
