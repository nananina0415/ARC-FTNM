#ifndef HAIKYU_NNIX_H
#define HAIKYU_NNIX_H

#include "browser_api.h"

void haikyu_nnix_run(void);
void haikyu_nnix_stop(void);
void haikyu_nnix_present(void);
void haikyu_nnix_audio_update(haikyu_milliseconds now);

/* 플랫폼 완료는 입력 처리와 같은 스레드에서 순서대로 전달한다. */
enum haikyu_nnix_job_kind {
    HAIKYU_JOB_FETCH, HAIKYU_JOB_BLOB, HAIKYU_JOB_BUFFER, HAIKYU_JOB_BITMAP,
    HAIKYU_JOB_AUDIO, HAIKYU_JOB_COMPLETE, HAIKYU_JOB_IMAGE_EVENT
};

struct haikyu_nnix_job {
    enum haikyu_nnix_job_kind kind;
    union {
        haikyu_fetch_callback fetch;
        haikyu_blob_callback blob;
        haikyu_array_buffer_callback buffer;
        haikyu_image_bitmap_callback bitmap;
        haikyu_audio_buffer_callback audio;
        haikyu_completion_callback complete;
        void (*image_event)(haikyu_html_image *image);
    } callback;
    void *result;
    void *user_data;
    bool success;
};

void haikyu_nnix_defer(struct haikyu_nnix_job job);
void haikyu_nnix_cancel_image_event(const haikyu_html_image *image);

struct haikyu_image_bitmap {
    struct haikyu_size size;
    uint8_t *pixels;
};

const haikyu_image_bitmap *haikyu_nnix_image_element(const haikyu_html_image *image);
const haikyu_image_bitmap *haikyu_nnix_canvas_image(const haikyu_canvas *canvas);
const int16_t *haikyu_nnix_pcm_samples(const haikyu_array_buffer *buffer, size_t *sample_count);

typedef struct haikyu_pcm_stream haikyu_pcm_stream;
haikyu_pcm_stream *haikyu_nnix_pcm_open(const char *url);
void haikyu_nnix_pcm_close(haikyu_pcm_stream *stream);
bool haikyu_nnix_pcm_rewind(haikyu_pcm_stream *stream);
size_t haikyu_nnix_pcm_read(haikyu_pcm_stream *stream, int16_t *samples, size_t capacity);

#endif
