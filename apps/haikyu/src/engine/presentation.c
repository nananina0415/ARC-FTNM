#include <stdio.h>
#include <string.h>
#include "presentation.h"

static unsigned rounded_pixels(haikyu_number value)
{
    return ((int64_t)value + HAIKYU_NUMBER_ONE / 2) / HAIKYU_NUMBER_ONE;
}

static void renderer_resize(struct haikyu_event *event, void *user_data)
{
    (void)event;
    struct haikyu_renderer *renderer = user_data;
    struct haikyu_window_metrics metrics = haikyu_window_get_metrics();
    haikyu_number x_scale = haikyu_ratio(metrics.inner_width, HAIKYU_VIEW_WIDTH);
    haikyu_number y_scale = haikyu_ratio(metrics.inner_height, HAIKYU_VIEW_HEIGHT);
    haikyu_number scale = x_scale < y_scale ? x_scale : y_scale;
    if (scale <= 0)
        return;
    haikyu_number device_scale = metrics.device_pixel_ratio > 0 ? metrics.device_pixel_ratio : HAIKYU_NUMBER_ONE;
    haikyu_number backing_scale = haikyu_multiply(scale, device_scale);
    haikyu_canvas_set_size(renderer->canvas, rounded_pixels(HAIKYU_VIEW_WIDTH * backing_scale),
                           rounded_pixels(HAIKYU_VIEW_HEIGHT * backing_scale));
    char width[24], height[24];
    sprintf(width, "%upx", rounded_pixels(HAIKYU_VIEW_WIDTH * scale));
    sprintf(height, "%upx", rounded_pixels(HAIKYU_VIEW_HEIGHT * scale));
    haikyu_canvas_set_style_size(renderer->canvas, width, height);
    haikyu_canvas_set_transform(renderer->context, backing_scale, 0, 0, backing_scale, 0, 0);
}

bool haikyu_renderer_init(struct haikyu_renderer *renderer, haikyu_canvas *canvas,
                           const struct haikyu_render_asset *assets, size_t asset_count)
{
    if (!canvas)
        return false;
    haikyu_canvas_context *context = haikyu_canvas_get_context_2d(canvas);
    if (!context)
        return false;
    *renderer = (struct haikyu_renderer){canvas, context, assets, asset_count};
    renderer_resize(NULL, renderer);
    haikyu_add_event_listener(HAIKYU_WINDOW, HAIKYU_RESIZE, renderer_resize, renderer, false);
    return true;
}

void haikyu_renderer_destroy(struct haikyu_renderer *renderer)
{
    if (renderer->context)
        haikyu_remove_event_listener(HAIKYU_WINDOW, HAIKYU_RESIZE, renderer_resize, renderer);
    *renderer = (struct haikyu_renderer){0};
}

void haikyu_renderer_clear(const struct haikyu_renderer *renderer)
{
    haikyu_canvas_clear_rect(renderer->context, (struct haikyu_rect){
        0, 0, HAIKYU_VIEW_WIDTH * HAIKYU_NUMBER_ONE, HAIKYU_VIEW_HEIGHT * HAIKYU_NUMBER_ONE,
    });
}

static const struct haikyu_render_asset *lookup_asset(const struct haikyu_renderer *renderer, const char *id)
{
    if (id)
        for (size_t i = 0; i < renderer->asset_count; ++i)
            if (strcmp(renderer->assets[i].id, id) == 0)
                return &renderer->assets[i];
    return NULL;
}

static const struct haikyu_action_def *sprite_action(const struct haikyu_entity *entity)
{
    enum haikyu_action action = entity->state.action;
    if (entity->definition->role == HAIKYU_ROLE_PLAYER && !entity->state.on_ground &&
        (action == HAIKYU_ACTION_IDLE || action == HAIKYU_ACTION_RUN || action == HAIKYU_ACTION_RECEIVE))
        action = HAIKYU_ACTION_JUMP;
    const struct haikyu_action_def *definition = haikyu_entity_action(entity, action);
    return definition ? definition : haikyu_entity_action(entity, HAIKYU_ACTION_DEFAULT);
}

static size_t frame_index(const struct haikyu_entity_state *state, const struct haikyu_action_def *action)
{
    if (!action)
        return 0;
    struct haikyu_frames frames = action->sprites.directional && state->facing < 0 ? action->sprites.left :
                                                                                      action->sprites.right;
    if (frames.count <= 1)
        return frames.start;
    if (state->action_duration) {
        unsigned tick = state->action_tick < state->action_duration ? state->action_tick : state->action_duration;
        uint64_t index = (uint64_t)(frames.count - 1) * tick + state->action_duration / 2;
        return frames.start + index / state->action_duration;
    }
    if (action->frame_ms) {
        uint64_t frame = (uint64_t)state->action_tick * HAIKYU_MILLISECONDS_PER_SECOND /
                         ((uint64_t)action->frame_ms * HAIKYU_TICKS_PER_SECOND);
        return frames.start + frame % frames.count;
    }
    return frames.start;
}

static void draw_entity(const struct haikyu_renderer *renderer, const struct haikyu_entity *entity)
{
    const struct haikyu_entity_def *definition = entity->definition;
    const struct haikyu_render_asset *asset = lookup_asset(renderer, definition->asset_id);
    if (!asset || definition->size.x <= 0 || definition->size.y <= 0)
        return;

    const struct haikyu_action_def *action = sprite_action(entity);
    const struct haikyu_sprite_frame *frame = NULL;
    const haikyu_image_bitmap *image = asset->image;
    if (asset->frames) {
        size_t index = frame_index(&entity->state, action);
        if (index >= asset->frame_count)
            return;
        frame = &asset->frames[index];
        image = frame->image;
    }
    if (!image)
        return;

    haikyu_number width = definition->size.x;
    haikyu_number height = definition->size.y;
    bool at_viewport_floor = definition->layer == HAIKYU_LAYER_BACKGROUND || definition->role == HAIKYU_ROLE_NET;
    haikyu_number floor = (HAIKYU_VIEW_HEIGHT - (at_viewport_floor ? 0 : HAIKYU_FLOOR_OFFSET)) * HAIKYU_NUMBER_ONE;
    haikyu_number center_x = entity->state.position.x;
    haikyu_number center_y = floor - entity->state.position.y - (definition->centered ? 0 : height / 2);
    bool flip_horizontal = (!action || !action->sprites.directional) && entity->state.facing < 0;
    struct haikyu_rect destination = {-width / 2, -height / 2, width, height};
    struct haikyu_image_source source = {.kind = HAIKYU_IMAGE_BITMAP, .value.bitmap = image};
    haikyu_canvas_context *context = renderer->context;
    haikyu_canvas_save(context);
    haikyu_canvas_translate(context, center_x, center_y);
    if (flip_horizontal || definition->flip_vertical)
        haikyu_canvas_scale(context, flip_horizontal ? -HAIKYU_NUMBER_ONE : HAIKYU_NUMBER_ONE,
                            definition->flip_vertical ? -HAIKYU_NUMBER_ONE : HAIKYU_NUMBER_ONE);
    if (frame)
        haikyu_canvas_draw_image_region(context, source, frame->source, destination);
    else
        haikyu_canvas_draw_image_scaled(context, source, destination);
    haikyu_canvas_restore(context);
}

void haikyu_renderer_draw_layer(const struct haikyu_renderer *renderer, const struct haikyu_scene *scene,
                                enum haikyu_layer layer)
{
    for (size_t i = 0; i < scene->count; ++i)
        if (scene->entities[i].definition->layer == layer)
            draw_entity(renderer, &scene->entities[i]);
}

void haikyu_renderer_draw(const struct haikyu_renderer *renderer, const struct haikyu_scene *scene)
{
    for (enum haikyu_layer layer = HAIKYU_LAYER_BACKGROUND; layer < HAIKYU_LAYER_COUNT; ++layer)
        haikyu_renderer_draw_layer(renderer, scene, layer);
}

static void draw_frame(haikyu_milliseconds timestamp, void *user_data)
{
    struct haikyu_frame_driver *driver = user_data;
    driver->pending = false;
    unsigned ticks = haikyu_clock_advance(&driver->clock, timestamp);
    for (unsigned i = 0; i < ticks && driver->running && !driver->pending; ++i)
        driver->tick(driver->user_data);
    if (driver->running && !driver->pending)
        driver->draw(driver->user_data);
    if (driver->running && !driver->pending) {
        driver->handle = haikyu_request_animation_frame(draw_frame, driver);
        driver->pending = true;
    }
}

bool haikyu_frame_start(struct haikyu_frame_driver *driver, haikyu_frame_step tick,
                        haikyu_frame_step draw, void *user_data)
{
    if (driver->running || !tick || !draw)
        return false;
    driver->tick = tick;
    driver->draw = draw;
    driver->user_data = user_data;
    haikyu_clock_reset(&driver->clock, haikyu_performance_now());
    driver->running = true;
    driver->handle = haikyu_request_animation_frame(draw_frame, driver);
    driver->pending = true;
    return true;
}

void haikyu_frame_stop(struct haikyu_frame_driver *driver)
{
    driver->running = false;
    if (driver->pending) {
        haikyu_cancel_animation_frame(driver->handle);
        driver->pending = false;
    }
}
