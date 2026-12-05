#ifndef HAIKYU_PLATFORM_H
#define HAIKYU_PLATFORM_H

#include "browser_api.h"

enum { HAIKYU_FRAME_BUFFER_COUNT = 2 };

bool haikyu_port_init(void);
void haikyu_port_shutdown(void);
void haikyu_port_run(void);
void haikyu_port_stop(void);
unsigned haikyu_port_draw_buffer_index(void);
void haikyu_port_present(void);
bool haikyu_port_capture_background(void);
void haikyu_port_restore_background(void);
void haikyu_port_restore_background_region(const haikyu_canvas_context *ctx, struct haikyu_rect region);
void haikyu_port_release_background(void);
void haikyu_port_audio_update(haikyu_milliseconds now);

enum haikyu_panel_key {
    HAIKYU_PANEL_NONE,
    HAIKYU_PANEL_LEFT, HAIKYU_PANEL_RIGHT, HAIKYU_PANEL_UP, HAIKYU_PANEL_DOWN,
    HAIKYU_PANEL_A, HAIKYU_PANEL_B, HAIKYU_PANEL_C, HAIKYU_PANEL_D,
    HAIKYU_PANEL_W, HAIKYU_PANEL_X, HAIKYU_PANEL_Y, HAIKYU_PANEL_Z, HAIKYU_PANEL_M, HAIKYU_PANEL_P,
    HAIKYU_PANEL_KEY_COUNT,
};

enum haikyu_panel_key haikyu_port_panel_key(const struct haikyu_event *event);
void haikyu_port_pointer_down(haikyu_number x, haikyu_number y, bool right_button);

/* 플랫폼 완료는 입력 처리와 같은 스레드에서 순서대로 전달한다. */
enum haikyu_port_job_kind {
    HAIKYU_JOB_FETCH, HAIKYU_JOB_BLOB, HAIKYU_JOB_BUFFER, HAIKYU_JOB_BITMAP,
    HAIKYU_JOB_AUDIO, HAIKYU_JOB_COMPLETE, HAIKYU_JOB_IMAGE_EVENT
};

struct haikyu_port_job {
    enum haikyu_port_job_kind kind;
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

void haikyu_port_defer(struct haikyu_port_job job);
void haikyu_port_cancel_image_event(const haikyu_html_image *image);

struct haikyu_image_bitmap {
    struct haikyu_size size;
    uint8_t *pixels;
};

const haikyu_image_bitmap *haikyu_port_image_element(const haikyu_html_image *image);
const haikyu_image_bitmap *haikyu_port_canvas_image(const haikyu_canvas *canvas);
const int16_t *haikyu_port_pcm_samples(const haikyu_array_buffer *buffer, size_t *sample_count);

typedef struct haikyu_pcm_stream haikyu_pcm_stream;
haikyu_pcm_stream *haikyu_port_pcm_open(const char *url);
void haikyu_port_pcm_close(haikyu_pcm_stream *stream);
bool haikyu_port_pcm_rewind(haikyu_pcm_stream *stream);
size_t haikyu_port_pcm_read(haikyu_pcm_stream *stream, int16_t *samples, size_t capacity);

#endif
