#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "backend.h"

enum { PATH_BYTES = 96, PACK_HEADER_BYTES = 8, RECORD_BYTES = PATH_BYTES + 16 };
enum { PACK_IMAGE = 1, PACK_AUDIO = 2 };
static const char pack_path[] = HAIKYU_FILE_ROOT "haikyu.pak";

struct pack_record {
    uint32_t kind, offset, length;
    unsigned width, height;
};

struct haikyu_response { unsigned status; struct pack_record record; };
struct haikyu_blob { struct pack_record record; };
struct haikyu_array_buffer { size_t size; unsigned kind; uint8_t *bytes; };
struct haikyu_url { char *href; };
struct haikyu_pcm_stream { FILE *file; struct pack_record record; uint32_t remaining; };

struct haikyu_html_image {
    haikyu_image_bitmap *bitmap;
    haikyu_event_listener onload, onerror;
    void *load_data, *error_data;
};

static unsigned read16(const uint8_t *bytes)
{
    return (unsigned)bytes[0] << 8 | bytes[1];
}

static uint32_t read32(const uint8_t *bytes)
{
    return (uint32_t)read16(bytes) << 16 | read16(bytes + 2);
}

static int hex_digit(unsigned char ch)
{
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    ch |= 32;
    return ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : -1;
}

static bool asset_name(const char *url, char name[PATH_BYTES])
{
    if (!url)
        return false;
    while (*url == '/')
        ++url;
    size_t length = 0;
    while (*url && *url != '?' && *url != '#') {
        unsigned char ch = *url++;
        if (ch == '%') {
            if (!url[0] || !url[1])
                return false;
            int high = hex_digit(url[0]), low = hex_digit(url[1]);
            if (high < 0 || low < 0)
                return false;
            ch = high * 16 + low;
            url += 2;
        }
        if (!ch || length + 1 >= PATH_BYTES)
            return false;
        name[length++] = ch;
    }
    name[length] = '\0';
    return strncmp(name, "asset/", sizeof "asset/" - 1) == 0;
}

static bool read_exact(FILE *file, void *output, size_t size)
{
    uint8_t *bytes = output;
    while (size) {
        size_t count = fread(bytes, 1, size, file);
        if (!count)
            return false;
        bytes += count;
        size -= count;
    }
    return true;
}

static unsigned find_record(const char *url, struct pack_record *record)
{
    char name[PATH_BYTES];
    if (!asset_name(url, name))
        return 404;
    FILE *file = fopen(pack_path, "rb");
    if (!file)
        return 404;
    uint8_t header[PACK_HEADER_BYTES];
    unsigned status = 500;
    long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    if (size >= PACK_HEADER_BYTES && fseek(file, 0, SEEK_SET) == 0 &&
        read_exact(file, header, sizeof header) && memcmp(header, "HKP1", 4) == 0) {
        uint32_t count = read32(header + 4);
        if (count <= (uint64_t)(size - PACK_HEADER_BYTES) / RECORD_BYTES) {
            uint64_t table_end = PACK_HEADER_BYTES + (uint64_t)count * RECORD_BYTES;
            status = 404;
            for (uint32_t i = 0; i < count; ++i) {
                uint8_t entry[RECORD_BYTES];
                if (!read_exact(file, entry, sizeof entry)) {
                    status = 500;
                    break;
                }
                if (strncmp((const char *)entry, name, PATH_BYTES) != 0)
                    continue;
                const uint8_t *fields = entry + PATH_BYTES;
                *record = (struct pack_record){
                    read32(fields), read32(fields + 4), read32(fields + 8), read16(fields + 12), read16(fields + 14),
                };
                status = record->offset >= table_end && record->length &&
                         (uint64_t)record->offset + record->length <= (uint64_t)size ? 200 : 500;
                break;
            }
        }
    }
    fclose(file);
    return status;
}

static uint8_t *read_record(struct pack_record record)
{
    uint8_t *bytes = malloc(record.length);
    if (!bytes)
        return NULL;
    FILE *file = fopen(pack_path, "rb");
    bool ok = file && fseek(file, record.offset, SEEK_SET) == 0 &&
              read_exact(file, bytes, record.length);
    if (file)
        fclose(file);
    if (!ok) {
        free(bytes);
        return NULL;
    }
    return bytes;
}

static haikyu_image_bitmap *read_bitmap(struct pack_record record)
{
    if (record.kind != PACK_IMAGE || !record.width || !record.height ||
        (uint64_t)record.width * record.height * 4 != record.length)
        return NULL;
    haikyu_image_bitmap *bitmap = malloc(sizeof *bitmap);
    if (!bitmap)
        return NULL;
    bitmap->size = (struct haikyu_size){record.width, record.height};
    bitmap->pixels = read_record(record);
    if (!bitmap->pixels) {
        free(bitmap);
        return NULL;
    }
    return bitmap;
}

static void decode_pcm(void *pcm, size_t length)
{
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    /* 에셋 묶음의 PCM 바이트 순서는 big-endian이다. */
    uint8_t *bytes = pcm;
    for (size_t i = 0; i + 1 < length; i += 2) {
        uint8_t high = bytes[i];
        bytes[i] = bytes[i + 1];
        bytes[i + 1] = high;
    }
#else
    (void)pcm;
    (void)length;
#endif
}

static haikyu_array_buffer *read_buffer(struct pack_record record)
{
    haikyu_array_buffer *buffer = malloc(sizeof *buffer);
    if (!buffer)
        return NULL;
    *buffer = (haikyu_array_buffer){.size = record.length, .kind = record.kind, .bytes = read_record(record)};
    if (!buffer->bytes) {
        free(buffer);
        return NULL;
    }
    if (record.kind == PACK_AUDIO)
        decode_pcm(buffer->bytes, buffer->size);
    return buffer;
}

void haikyu_fetch(const char *url, haikyu_fetch_callback callback, void *user_data)
{
    haikyu_response *response = malloc(sizeof *response);
    if (response)
        response->status = find_record(url, &response->record);
    haikyu_port_defer((struct haikyu_port_job){
        .kind = HAIKYU_JOB_FETCH, .callback.fetch = callback, .result = response, .user_data = user_data,
    });
}

bool haikyu_response_is_ok(const haikyu_response *response) { return response->status == 200; }
unsigned haikyu_response_get_status(const haikyu_response *response) { return response->status; }
void haikyu_response_destroy(haikyu_response *response) { free(response); }

void haikyu_response_blob(haikyu_response *response, haikyu_blob_callback callback, void *user_data)
{
    haikyu_blob *blob = haikyu_response_is_ok(response) ? malloc(sizeof *blob) : NULL;
    if (blob)
        blob->record = response->record;
    haikyu_port_defer((struct haikyu_port_job){
        .kind = HAIKYU_JOB_BLOB, .callback.blob = callback, .result = blob, .user_data = user_data,
    });
}

void haikyu_response_array_buffer(haikyu_response *response, haikyu_array_buffer_callback callback, void *user_data)
{
    haikyu_array_buffer *buffer = haikyu_response_is_ok(response) ? read_buffer(response->record) : NULL;
    haikyu_port_defer((struct haikyu_port_job){
        .kind = HAIKYU_JOB_BUFFER, .callback.buffer = callback, .result = buffer, .user_data = user_data,
    });
}

size_t haikyu_blob_get_size(const haikyu_blob *blob) { return blob->record.length; }
void haikyu_blob_destroy(haikyu_blob *blob) { free(blob); }

void haikyu_array_buffer_destroy(haikyu_array_buffer *buffer)
{
    if (buffer) {
        free(buffer->bytes);
        free(buffer);
    }
}

haikyu_pcm_stream *haikyu_port_pcm_open(const char *url)
{
    struct pack_record record;
    if (find_record(url, &record) != 200 || record.kind != PACK_AUDIO ||
        record.length % (sizeof(int16_t) * AUDIO_CHANNELS))
        return NULL;
    haikyu_pcm_stream *stream = malloc(sizeof *stream);
    if (!stream)
        return NULL;
    FILE *file = fopen(pack_path, "rb");
    if (!file) {
        free(stream);
        return NULL;
    }
    *stream = (haikyu_pcm_stream){file, record, 0};
    if (!haikyu_port_pcm_rewind(stream)) {
        haikyu_port_pcm_close(stream);
        return NULL;
    }
    return stream;
}

void haikyu_port_pcm_close(haikyu_pcm_stream *stream)
{
    if (stream) {
        fclose(stream->file);
        free(stream);
    }
}

bool haikyu_port_pcm_rewind(haikyu_pcm_stream *stream)
{
    bool ok = fseek(stream->file, stream->record.offset, SEEK_SET) == 0;
    stream->remaining = ok ? stream->record.length : 0;
    return ok;
}

size_t haikyu_port_pcm_read(haikyu_pcm_stream *stream, int16_t *samples, size_t capacity)
{
    size_t bytes = capacity * sizeof *samples;
    if (bytes > stream->remaining)
        bytes = stream->remaining;
    if (!read_exact(stream->file, samples, bytes)) {
        stream->remaining = 0;
        return 0;
    }
    decode_pcm(samples, bytes);
    stream->remaining -= bytes;
    return bytes / sizeof *samples;
}

const int16_t *haikyu_port_pcm_samples(const haikyu_array_buffer *buffer, size_t *sample_count)
{
    if (!buffer || buffer->kind != PACK_AUDIO || buffer->size % (sizeof(int16_t) * AUDIO_CHANNELS))
        return NULL;
    *sample_count = buffer->size / sizeof(int16_t);
    return (const int16_t *)buffer->bytes;
}

const haikyu_image_bitmap *haikyu_port_image_element(const haikyu_html_image *image)
{
    return image ? image->bitmap : NULL;
}

static haikyu_image_bitmap *copy_bitmap(const haikyu_image_bitmap *source)
{
    if (!source)
        return NULL;
    haikyu_image_bitmap *copy = malloc(sizeof *copy);
    if (!copy)
        return NULL;
    size_t length = (size_t)source->size.width * source->size.height * 4;
    *copy = (haikyu_image_bitmap){.size = source->size, .pixels = malloc(length)};
    if (!copy->pixels) {
        free(copy);
        return NULL;
    }
    memcpy(copy->pixels, source->pixels, length);
    return copy;
}

void haikyu_create_image_bitmap(struct haikyu_image_source source, haikyu_image_bitmap_callback callback, void *user_data)
{
    haikyu_image_bitmap *image = NULL;
    switch (source.kind) {
    case HAIKYU_IMAGE_BITMAP: image = copy_bitmap(source.value.bitmap); break;
    case HAIKYU_IMAGE_ELEMENT: image = copy_bitmap(haikyu_port_image_element(source.value.element)); break;
    case HAIKYU_IMAGE_BLOB: image = read_bitmap(source.value.blob->record); break;
    case HAIKYU_IMAGE_OFFSCREEN_CANVAS: image = copy_bitmap(haikyu_port_canvas_image(source.value.offscreen_canvas)); break;
    }
    haikyu_port_defer((struct haikyu_port_job){
        .kind = HAIKYU_JOB_BITMAP, .callback.bitmap = callback, .result = image, .user_data = user_data,
    });
}

struct haikyu_size haikyu_image_bitmap_get_size(const haikyu_image_bitmap *image) { return image->size; }

void haikyu_image_bitmap_destroy(haikyu_image_bitmap *image)
{
    if (image) {
        free(image->pixels);
        free(image);
    }
}

haikyu_html_image *haikyu_html_image_create(void)
{
    haikyu_html_image *image = malloc(sizeof *image);
    if (image)
        *image = (haikyu_html_image){0};
    return image;
}

void haikyu_html_image_destroy(haikyu_html_image *image)
{
    haikyu_port_cancel_image_event(image);
    haikyu_image_bitmap_destroy(image->bitmap);
    free(image);
}

struct haikyu_size haikyu_html_image_get_natural_size(const haikyu_html_image *image)
{
    return image->bitmap ? image->bitmap->size : (struct haikyu_size){0, 0};
}

void haikyu_html_image_set_onload(haikyu_html_image *image, haikyu_event_listener listener, void *user_data)
{
    image->onload = listener;
    image->load_data = user_data;
}

void haikyu_html_image_set_onerror(haikyu_html_image *image, haikyu_event_listener listener, void *user_data)
{
    image->onerror = listener;
    image->error_data = user_data;
}

static void notify_image(haikyu_html_image *image)
{
    struct haikyu_event event = {.type = image->bitmap ? HAIKYU_LOAD : HAIKYU_ERROR};
    haikyu_event_listener callback = image->bitmap ? image->onload : image->onerror;
    if (callback)
        callback(&event, image->bitmap ? image->load_data : image->error_data);
}

void haikyu_html_image_set_src(haikyu_html_image *image, const char *url)
{
    haikyu_port_cancel_image_event(image);
    haikyu_image_bitmap_destroy(image->bitmap);
    struct pack_record record;
    image->bitmap = find_record(url, &record) == 200 ? read_bitmap(record) : NULL;
    haikyu_port_defer((struct haikyu_port_job){
        .kind = HAIKYU_JOB_IMAGE_EVENT, .callback.image_event = notify_image, .result = image,
    });
}

haikyu_url *haikyu_url_create(const char *url, const char *base)
{
    size_t prefix = 0;
    if (url[0] != '/' && base)
        for (size_t i = 0; base[i]; ++i)
            if (base[i] == '/')
                prefix = i + 1;
    haikyu_url *result = malloc(sizeof *result);
    if (!result)
        return NULL;
    result->href = malloc(prefix + strlen(url) + 1);
    if (!result->href) {
        free(result);
        return NULL;
    }
    if (prefix)
        memcpy(result->href, base, prefix);
    strcpy(result->href + prefix, url);
    return result;
}

const char *haikyu_url_get_href(const haikyu_url *url) { return url->href; }
void haikyu_url_destroy(haikyu_url *url) { free(url->href); free(url); }
const char *haikyu_import_meta_url(void) { return "/src/game/SpriteGen.js"; }
