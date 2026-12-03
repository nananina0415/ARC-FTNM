#ifndef HAIKYU_PRESENTATION_H
#define HAIKYU_PRESENTATION_H

#include "engine.h"

struct haikyu_sprite_frame {
    const haikyu_image_bitmap *image;
    struct haikyu_rect source;
};

struct haikyu_render_asset {
    const char *id;
    const haikyu_image_bitmap *image;
    const struct haikyu_sprite_frame *frames;
    size_t frame_count;
};

struct haikyu_renderer {
    haikyu_canvas *canvas;
    haikyu_canvas_context *context;
    const struct haikyu_render_asset *assets;
    size_t asset_count;
};

/* 렌더러는 캔버스와 에셋을 빌린다. 종료 시 화면 크기 변경 리스너를 제거한다. */
bool haikyu_renderer_init(struct haikyu_renderer *renderer, haikyu_canvas *canvas,
                           const struct haikyu_render_asset *assets, size_t asset_count);
void haikyu_renderer_destroy(struct haikyu_renderer *renderer);
void haikyu_renderer_clear(const struct haikyu_renderer *renderer);
void haikyu_renderer_draw_layer(const struct haikyu_renderer *renderer, const struct haikyu_scene *scene,
                                enum haikyu_layer layer);
void haikyu_renderer_draw(const struct haikyu_renderer *renderer, const struct haikyu_scene *scene);

typedef void (*haikyu_frame_step)(void *user_data);
struct haikyu_frame_driver {
    struct haikyu_frame_clock clock;
    haikyu_animation_handle handle;
    bool running, pending;
    haikyu_frame_step tick, draw;
    void *user_data;
};

/* 드라이버는 0으로 초기화한다. 완료한 틱들을 그린 뒤 다음 프레임을 한 번 예약한다. */
bool haikyu_frame_start(struct haikyu_frame_driver *driver, haikyu_frame_step tick,
                        haikyu_frame_step draw, void *user_data);
void haikyu_frame_stop(struct haikyu_frame_driver *driver);

#endif
