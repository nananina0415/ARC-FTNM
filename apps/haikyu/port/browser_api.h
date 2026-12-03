#ifndef HAIKYU_BROWSER_API_H
#define HAIKYU_BROWSER_API_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 좌표·각도·배율은 16.16 고정소수점이다. 시간은 같은 16비트 소수부를 갖는 밀리초다. */
typedef int32_t haikyu_number;
typedef uint64_t haikyu_milliseconds;
enum { HAIKYU_FRACTION_BITS = 16, HAIKYU_NUMBER_ONE = 1 << HAIKYU_FRACTION_BITS };

enum haikyu_event_target {
    HAIKYU_DOCUMENT, HAIKYU_WINDOW, HAIKYU_GAME_CANVAS
};

enum haikyu_event_type {
    HAIKYU_KEYDOWN, HAIKYU_KEYUP, HAIKYU_POINTERDOWN, HAIKYU_CLICK,
    HAIKYU_CONTEXTMENU, HAIKYU_RESIZE, HAIKYU_LOAD, HAIKYU_ERROR
};

struct haikyu_event {
    enum haikyu_event_type type;
    union {
        struct { const char *code; unsigned key_code, location; } keyboard;
        struct { haikyu_number client_x, client_y; unsigned button; } pointer;
    } data;
    bool default_prevented;
};

typedef void (*haikyu_event_listener)(struct haikyu_event *event, void *user_data);

/* event와 code는 콜백 안에서만 유효하다. once 리스너는 첫 호출 전에 제거된다. */
void haikyu_add_event_listener(enum haikyu_event_target target, enum haikyu_event_type type,
                               haikyu_event_listener listener, void *user_data, bool once);
void haikyu_remove_event_listener(enum haikyu_event_target target, enum haikyu_event_type type,
                                  haikyu_event_listener listener, void *user_data);
void haikyu_prevent_default(struct haikyu_event *event);

struct haikyu_window_metrics {
    unsigned inner_width, inner_height;
    haikyu_number device_pixel_ratio;
};

struct haikyu_window_debug {
    bool show_hitboxes;
    bool no_score;
    void (*game_end)(void *user_data);
    void *user_data;
};

struct haikyu_window_metrics haikyu_window_get_metrics(void);
/* 디버그 값과 콜백은 게임이 설정한다. */
extern struct haikyu_window_debug haikyu_window_debug;

typedef struct haikyu_canvas haikyu_canvas;
typedef struct haikyu_canvas_context haikyu_canvas_context;
typedef struct haikyu_canvas_gradient haikyu_canvas_gradient;
typedef struct haikyu_image_bitmap haikyu_image_bitmap;
typedef struct haikyu_html_image haikyu_html_image;
typedef struct haikyu_blob haikyu_blob;

struct haikyu_size {
    unsigned width, height;
};

struct haikyu_rect {
    haikyu_number left, top, width, height;
};

/* 문서는 gameCanvas를 빌려주고 그 외 ID에는 NULL을 반환한다.
 * 2D 컨텍스트는 캔버스에 속하며 캔버스가 해제될 때 함께 무효화된다. */
haikyu_canvas *haikyu_document_get_element_by_id(const char *id);
haikyu_canvas *haikyu_offscreen_canvas_create(unsigned width, unsigned height);
void haikyu_offscreen_canvas_destroy(haikyu_canvas *canvas);
haikyu_canvas_context *haikyu_canvas_get_context_2d(haikyu_canvas *canvas);
struct haikyu_size haikyu_canvas_get_size(const haikyu_canvas *canvas);
void haikyu_canvas_set_size(haikyu_canvas *canvas, unsigned width, unsigned height);
void haikyu_canvas_set_style_size(haikyu_canvas *canvas, const char *width, const char *height);
struct haikyu_rect haikyu_canvas_get_bounding_client_rect(const haikyu_canvas *canvas);

enum haikyu_paint_kind { HAIKYU_PAINT_COLOR, HAIKYU_PAINT_GRADIENT };
struct haikyu_paint {
    enum haikyu_paint_kind kind;
    union { const char *color; const haikyu_canvas_gradient *gradient; } value;
};

enum haikyu_image_source_kind {
    HAIKYU_IMAGE_BITMAP, HAIKYU_IMAGE_ELEMENT, HAIKYU_IMAGE_BLOB, HAIKYU_IMAGE_OFFSCREEN_CANVAS
};

struct haikyu_image_source {
    enum haikyu_image_source_kind kind;
    union {
        const haikyu_image_bitmap *bitmap;
        const haikyu_html_image *element;
        const haikyu_blob *blob;
        const haikyu_canvas *offscreen_canvas;
    } value;
};

void haikyu_canvas_set_fill_style(haikyu_canvas_context *ctx, struct haikyu_paint paint);
void haikyu_canvas_set_stroke_style(haikyu_canvas_context *ctx, struct haikyu_paint paint);
void haikyu_canvas_set_global_alpha(haikyu_canvas_context *ctx, haikyu_number alpha);
void haikyu_canvas_set_line_width(haikyu_canvas_context *ctx, haikyu_number width);
void haikyu_canvas_set_line_cap(haikyu_canvas_context *ctx, const char *cap);
void haikyu_canvas_set_font(haikyu_canvas_context *ctx, const char *font);
void haikyu_canvas_set_text_align(haikyu_canvas_context *ctx, const char *align);
void haikyu_canvas_set_text_baseline(haikyu_canvas_context *ctx, const char *baseline);

void haikyu_canvas_save(haikyu_canvas_context *ctx);
void haikyu_canvas_restore(haikyu_canvas_context *ctx);
void haikyu_canvas_set_transform(haikyu_canvas_context *ctx, haikyu_number a, haikyu_number b, haikyu_number c,
                                 haikyu_number d, haikyu_number e, haikyu_number f);
void haikyu_canvas_translate(haikyu_canvas_context *ctx, haikyu_number x, haikyu_number y);
void haikyu_canvas_rotate(haikyu_canvas_context *ctx, haikyu_number radians);
void haikyu_canvas_scale(haikyu_canvas_context *ctx, haikyu_number x, haikyu_number y);

void haikyu_canvas_begin_path(haikyu_canvas_context *ctx);
void haikyu_canvas_move_to(haikyu_canvas_context *ctx, haikyu_number x, haikyu_number y);
void haikyu_canvas_line_to(haikyu_canvas_context *ctx, haikyu_number x, haikyu_number y);
void haikyu_canvas_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect);
void haikyu_canvas_round_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect, haikyu_number radius);
void haikyu_canvas_arc(haikyu_canvas_context *ctx, haikyu_number x, haikyu_number y, haikyu_number radius,
                       haikyu_number start_angle, haikyu_number end_angle, bool counterclockwise);
void haikyu_canvas_ellipse(haikyu_canvas_context *ctx, haikyu_number x, haikyu_number y,
                           haikyu_number radius_x, haikyu_number radius_y, haikyu_number rotation,
                           haikyu_number start_angle, haikyu_number end_angle, bool counterclockwise);
void haikyu_canvas_fill(haikyu_canvas_context *ctx);
void haikyu_canvas_stroke(haikyu_canvas_context *ctx);
void haikyu_canvas_set_line_dash(haikyu_canvas_context *ctx, const haikyu_number *segments, size_t count);

void haikyu_canvas_clear_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect);
void haikyu_canvas_fill_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect);
void haikyu_canvas_stroke_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect);
/* max_width가 NULL이면 텍스트 너비를 제한하지 않는다. */
void haikyu_canvas_fill_text(haikyu_canvas_context *ctx, const char *text, haikyu_number x,
                             haikyu_number y, const haikyu_number *max_width);
haikyu_canvas_gradient *haikyu_canvas_create_linear_gradient(haikyu_canvas_context *ctx,
    haikyu_number x0, haikyu_number y0, haikyu_number x1, haikyu_number y1);
haikyu_canvas_gradient *haikyu_canvas_create_radial_gradient(haikyu_canvas_context *ctx,
    haikyu_number x0, haikyu_number y0, haikyu_number r0, haikyu_number x1, haikyu_number y1, haikyu_number r1);
void haikyu_canvas_gradient_add_color_stop(haikyu_canvas_gradient *gradient, haikyu_number offset, const char *color);
void haikyu_canvas_gradient_destroy(haikyu_canvas_gradient *gradient);

/* 그리기 소스는 로드된 이미지 또는 비트맵이며, 잘라낼 영역은 원본 픽셀 좌표다. */
void haikyu_canvas_draw_image(haikyu_canvas_context *ctx, struct haikyu_image_source image,
                              haikyu_number dx, haikyu_number dy);
void haikyu_canvas_draw_image_scaled(haikyu_canvas_context *ctx, struct haikyu_image_source image,
                                     struct haikyu_rect destination);
void haikyu_canvas_draw_image_region(haikyu_canvas_context *ctx, struct haikyu_image_source image,
                                     struct haikyu_rect source, struct haikyu_rect destination);

haikyu_html_image *haikyu_html_image_create(void);
void haikyu_html_image_destroy(haikyu_html_image *image);
struct haikyu_size haikyu_html_image_get_natural_size(const haikyu_html_image *image);
void haikyu_html_image_set_onload(haikyu_html_image *image, haikyu_event_listener listener, void *user_data);
void haikyu_html_image_set_onerror(haikyu_html_image *image, haikyu_event_listener listener, void *user_data);
void haikyu_html_image_set_src(haikyu_html_image *image, const char *url);
struct haikyu_size haikyu_image_bitmap_get_size(const haikyu_image_bitmap *image);
void haikyu_image_bitmap_destroy(haikyu_image_bitmap *image);

typedef struct haikyu_response haikyu_response;
typedef struct haikyu_array_buffer haikyu_array_buffer;
typedef struct haikyu_url haikyu_url;
typedef void (*haikyu_fetch_callback)(haikyu_response *response, void *user_data);
typedef void (*haikyu_blob_callback)(haikyu_blob *blob, void *user_data);
typedef void (*haikyu_array_buffer_callback)(haikyu_array_buffer *buffer, void *user_data);
typedef void (*haikyu_image_bitmap_callback)(haikyu_image_bitmap *image, void *user_data);

/* 완료 콜백은 요청 함수가 반환된 뒤 게임 루프에서 한 번 호출된다.
 * NULL은 처리 실패다. HTTP 오류는 응답의 status와 ok로 구분한다.
 * 결과의 소유권은 콜백에 넘어간다. 입력 리소스는 완료까지 유효해야 하며 URL 문자열은 호출 중 복사된다. */
void haikyu_fetch(const char *url, haikyu_fetch_callback callback, void *user_data);
bool haikyu_response_is_ok(const haikyu_response *response);
unsigned haikyu_response_get_status(const haikyu_response *response);
void haikyu_response_blob(haikyu_response *response, haikyu_blob_callback callback, void *user_data);
void haikyu_response_array_buffer(haikyu_response *response, haikyu_array_buffer_callback callback, void *user_data);
void haikyu_response_destroy(haikyu_response *response);
size_t haikyu_blob_get_size(const haikyu_blob *blob);
void haikyu_blob_destroy(haikyu_blob *blob);
void haikyu_array_buffer_destroy(haikyu_array_buffer *buffer);
void haikyu_create_image_bitmap(struct haikyu_image_source source, haikyu_image_bitmap_callback callback, void *user_data);

haikyu_url *haikyu_url_create(const char *url, const char *base);
const char *haikyu_url_get_href(const haikyu_url *url);
void haikyu_url_destroy(haikyu_url *url);
const char *haikyu_import_meta_url(void);

typedef struct haikyu_audio_context haikyu_audio_context;
typedef struct haikyu_audio_node haikyu_audio_node;
typedef struct haikyu_audio_buffer haikyu_audio_buffer;
typedef struct haikyu_audio haikyu_audio;
typedef void (*haikyu_audio_buffer_callback)(haikyu_audio_buffer *buffer, void *user_data);
typedef void (*haikyu_completion_callback)(bool success, void *user_data);

/* 오디오 완료도 게임 루프에서 전달된다. 완료를 소비하지 않는 호출은 completion 콜백에 NULL을 전달한다. */
haikyu_audio_context *haikyu_audio_context_create(void);
void haikyu_audio_context_destroy(haikyu_audio_context *context);
void haikyu_audio_context_resume(haikyu_audio_context *context, haikyu_completion_callback callback, void *user_data);
void haikyu_audio_context_decode_audio_data(haikyu_audio_context *context, haikyu_array_buffer *data,
                                            haikyu_audio_buffer_callback callback, void *user_data);
haikyu_audio_node *haikyu_audio_context_get_destination(haikyu_audio_context *context);
haikyu_audio_node *haikyu_audio_context_create_buffer_source(haikyu_audio_context *context);
haikyu_audio_node *haikyu_audio_context_create_gain(haikyu_audio_context *context);
/* connect는 전달받은 목적지를 빌려서 반환한다. context의 기본 목적지는 context가 소유한다. */
haikyu_audio_node *haikyu_audio_node_connect(haikyu_audio_node *node, haikyu_audio_node *destination);
/* 호출자 참조를 해제한다. 재생 중인 그래프와 버퍼는 오디오 컨텍스트가 보유한다. */
void haikyu_audio_node_destroy(haikyu_audio_node *node);
void haikyu_audio_gain_set_value(haikyu_audio_node *gain, haikyu_number value);
void haikyu_audio_buffer_source_set_buffer(haikyu_audio_node *source, haikyu_audio_buffer *buffer);
void haikyu_audio_buffer_source_start(haikyu_audio_node *source);
size_t haikyu_audio_buffer_get_length(const haikyu_audio_buffer *buffer);
void haikyu_audio_buffer_destroy(haikyu_audio_buffer *buffer);

haikyu_audio *haikyu_audio_create(const char *url);
void haikyu_audio_destroy(haikyu_audio *audio);
void haikyu_audio_set_loop(haikyu_audio *audio, bool loop);
void haikyu_audio_set_volume(haikyu_audio *audio, haikyu_number volume);
void haikyu_audio_play(haikyu_audio *audio, haikyu_completion_callback callback, void *user_data);
void haikyu_audio_pause(haikyu_audio *audio);

typedef unsigned haikyu_animation_handle;
typedef void (*haikyu_animation_callback)(haikyu_milliseconds timestamp, void *user_data);
/* 두 시간값은 같은 단조 시계를 쓰며, 각 요청은 콜백을 한 번만 예약한다. */
haikyu_milliseconds haikyu_performance_now(void);
haikyu_animation_handle haikyu_request_animation_frame(haikyu_animation_callback callback, void *user_data);
void haikyu_cancel_animation_frame(haikyu_animation_handle handle);

/* 값이 없으면 NULL을 반환한다. 읽은 문자열은 호출자가 해제한다. */
char *haikyu_local_storage_get_item(const char *key);
bool haikyu_local_storage_set_item(const char *key, const char *value);
void haikyu_local_storage_free_item(char *value);

typedef struct haikyu_key_bindings haikyu_key_bindings;
/* 조작키 설정 편집에는 원본과 독립적인 복사본이 필요하다. */
haikyu_key_bindings *haikyu_structured_clone(const haikyu_key_bindings *bindings);
void haikyu_key_bindings_destroy(haikyu_key_bindings *bindings);
void haikyu_console_warn(const char *format, ...);

#endif
