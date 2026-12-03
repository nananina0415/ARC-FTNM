#include <string.h>
#include "assets.h"
#include "nnix.h"

enum preview_asset { COURT, NET, BALL, LEFT_PLAYER, RIGHT_PLAYER, TITLE, IMAGE_COUNT };
enum { SPRITE_CELL = 127, PLAYER_SIZE = 80, PLAYER_MOVE = 6 };
#define PIXELS(n) ((n) * HAIKYU_NUMBER_ONE)

static const char *const image_urls[] = {
    [TITLE] = "/asset/start.png",
    [COURT] = "/asset/background.png",
    [NET] = "/asset/net.img.svg",
    [BALL] = "/asset/ball.img32.svg",
    [LEFT_PLAYER] = "/asset/character/히나타쇼요.png",
    [RIGHT_PLAYER] = "/asset/character/카게야마토비오.png",
};

static const struct haikyu_key_binding bindings[] = {
    {"KeyA", HAIKYU_PLAYER_LEFT, HAIKYU_BUTTON_LEFT},
    {"KeyD", HAIKYU_PLAYER_LEFT, HAIKYU_BUTTON_RIGHT},
    {"KeyW", HAIKYU_PLAYER_LEFT, HAIKYU_BUTTON_UP},
    {"KeyS", HAIKYU_PLAYER_LEFT, HAIKYU_BUTTON_DOWN},
    {"ShiftLeft", HAIKYU_PLAYER_LEFT, HAIKYU_BUTTON_ACTION},
    {"KeyB", HAIKYU_PLAYER_LEFT, HAIKYU_BUTTON_DOUBLE_UP},
    {"Enter", HAIKYU_PLAYER_LEFT, HAIKYU_BUTTON_CONFIRM},
};

static const struct haikyu_action_def idle_sprite = {
    .sprites = {.right = {0, 1}, .left = {1, 1}, .directional = true},
};

static const struct haikyu_entity_def preview_entities[] = {
    [COURT] = {.asset_id = "court", .layer = HAIKYU_LAYER_BACKGROUND,
               .size = {PIXELS(HAIKYU_VIEW_WIDTH), PIXELS(HAIKYU_VIEW_HEIGHT)}},
    [NET] = {.asset_id = "net", .role = HAIKYU_ROLE_NET, .layer = HAIKYU_LAYER_ENTITY, .size = {PIXELS(20), PIXELS(200)}},
    [BALL] = {.asset_id = "ball", .role = HAIKYU_ROLE_BALL, .layer = HAIKYU_LAYER_ENTITY, .centered = true,
              .size = {PIXELS(36), PIXELS(36)}},
    [LEFT_PLAYER] = {.asset_id = "left", .role = HAIKYU_ROLE_PLAYER, .layer = HAIKYU_LAYER_ENTITY,
                     .size = {PIXELS(PLAYER_SIZE), PIXELS(PLAYER_SIZE)}, .actions = {[HAIKYU_ACTION_IDLE] = &idle_sprite}},
    [RIGHT_PLAYER] = {.asset_id = "right", .role = HAIKYU_ROLE_PLAYER, .layer = HAIKYU_LAYER_ENTITY,
                      .size = {PIXELS(PLAYER_SIZE), PIXELS(PLAYER_SIZE)}, .actions = {[HAIKYU_ACTION_IDLE] = &idle_sprite}},
};

struct preview {
    struct haikyu_renderer renderer;
    struct haikyu_frame_driver driver;
    struct haikyu_input_system input;
    struct haikyu_effector effector;
    haikyu_image_bitmap *images[IMAGE_COUNT];
    haikyu_audio_buffer *select_sound;
    haikyu_audio *title_music, *court_music;
    struct haikyu_sprite_frame left_frames[2], right_frames[2];
    struct haikyu_render_asset assets[TITLE];
    struct haikyu_entity entities[TITLE];
    struct haikyu_scene scene;
    size_t next_image;
    bool ready, failed, dirty, court, confirm_held;
};

static void start_music(haikyu_audio *track)
{
    if (track) {
        haikyu_audio_set_loop(track, true);
        haikyu_audio_set_volume(track, HAIKYU_NUMBER_ONE * 2 / 5);
        haikyu_audio_play(track, NULL, NULL);
    }
}

static void finish_loading(haikyu_audio_buffer *sound, void *user_data)
{
    struct preview *preview = user_data;
    preview->select_sound = sound;
    preview->title_music = haikyu_audio_create("/asset/sound/배경음악.mp3");
    preview->court_music = haikyu_audio_create("/asset/sound/인게임배경음악.mp3");
    for (size_t i = 0; i < TITLE; ++i)
        preview->assets[i] = (struct haikyu_render_asset){.id = preview_entities[i].asset_id, .image = preview->images[i]};
    for (unsigned i = 0; i < 2; ++i) {
        if (!haikyu_sprite_frame_at(preview->images[LEFT_PLAYER], SPRITE_CELL, SPRITE_CELL, i, &preview->left_frames[i]) ||
            !haikyu_sprite_frame_at(preview->images[RIGHT_PLAYER], SPRITE_CELL, SPRITE_CELL, i, &preview->right_frames[i])) {
            preview->failed = true;
            preview->dirty = true;
            return;
        }
    }
    preview->assets[LEFT_PLAYER].frames = preview->left_frames;
    preview->assets[LEFT_PLAYER].frame_count = sizeof preview->left_frames / sizeof *preview->left_frames;
    preview->assets[RIGHT_PLAYER].frames = preview->right_frames;
    preview->assets[RIGHT_PLAYER].frame_count = sizeof preview->right_frames / sizeof *preview->right_frames;
    preview->ready = true;
    preview->dirty = true;
    start_music(preview->title_music);
}

static void load_next_image(struct preview *preview);

static void image_loaded(haikyu_image_bitmap *image, void *user_data)
{
    struct preview *preview = user_data;
    if (!image) {
        haikyu_console_warn("asset load failed: %s", image_urls[preview->next_image]);
        preview->failed = true;
        preview->dirty = true;
        return;
    }
    preview->images[preview->next_image++] = image;
    load_next_image(preview);
}

static void load_next_image(struct preview *preview)
{
    if (preview->next_image == IMAGE_COUNT) {
        if (!haikyu_load_sound(preview->effector.context, "/asset/sound/선택.mp3", finish_loading, preview))
            finish_loading(NULL, preview);
    } else if (!haikyu_load_bitmap(image_urls[preview->next_image], image_loaded, preview)) {
        preview->failed = true;
        preview->dirty = true;
    }
}

static void key_event(struct haikyu_event *event, void *user_data)
{
    struct preview *preview = user_data;
    if (event->type == HAIKYU_KEYDOWN && strcmp(event->data.keyboard.code, "Escape") == 0) {
        haikyu_nnix_stop();
        return;
    }
    haikyu_input_key_event(&preview->input, event, bindings, sizeof bindings / sizeof *bindings, haikyu_performance_now());
}

static void preview_tick(void *user_data)
{
    struct preview *preview = user_data;
    struct haikyu_inputs inputs = haikyu_input_take_tick(&preview->input);
    unsigned buttons = inputs.buttons[HAIKYU_PLAYER_LEFT];
    bool confirm = (buttons & (1u << HAIKYU_BUTTON_CONFIRM)) != 0;
    if (preview->ready && confirm && !preview->confirm_held) {
        preview->court = !preview->court;
        haikyu_audio_pause(preview->court ? preview->title_music : preview->court_music);
        start_music(preview->court ? preview->court_music : preview->title_music);
        haikyu_effector_play_sound(&preview->effector, preview->select_sound, HAIKYU_NUMBER_ONE);
        preview->dirty = true;
    }
    preview->confirm_held = confirm;
    if (!preview->court)
        return;
    int direction = ((buttons & (1u << HAIKYU_BUTTON_RIGHT)) != 0) -
                    ((buttons & (1u << HAIKYU_BUTTON_LEFT)) != 0);
    if (direction) {
        struct haikyu_entity *player = &preview->entities[LEFT_PLAYER];
        haikyu_number x = player->state.position.x + direction * PIXELS(PLAYER_MOVE);
        if (x >= PIXELS(PLAYER_SIZE / 2) && x <= PIXELS(HAIKYU_VIEW_WIDTH / 2 - PLAYER_SIZE / 2)) {
            player->state.position.x = x;
            preview->dirty = true;
        }
        if (player->state.facing != direction) {
            player->state.facing = direction;
            preview->dirty = true;
        }
    }
}

static void preview_draw(void *user_data)
{
    struct preview *preview = user_data;
    if (!preview->dirty)
        return;
    preview->dirty = false;
    haikyu_canvas_context *ctx = preview->renderer.context;
    haikyu_renderer_clear(&preview->renderer);
    if (preview->court) {
        haikyu_renderer_draw(&preview->renderer, &preview->scene);
    } else if (preview->ready) {
        haikyu_canvas_draw_image_scaled(ctx, (struct haikyu_image_source){
            .kind = HAIKYU_IMAGE_BITMAP, .value.bitmap = preview->images[TITLE],
        }, (struct haikyu_rect){0, 0, PIXELS(HAIKYU_VIEW_WIDTH), PIXELS(HAIKYU_VIEW_HEIGHT)});
    }
    const char *hint = preview->failed ? "haikyu.pak 파일을 읽을 수 없습니다.  X 나가기" :
                       preview->ready ? "W 화면 전환    X 나가기" : "에셋 불러오는 중";
    haikyu_canvas_set_fill_style(ctx, (struct haikyu_paint){.kind = HAIKYU_PAINT_COLOR, .value.color = "#202030d0"});
    haikyu_canvas_fill_rect(ctx, (struct haikyu_rect){0, PIXELS(HAIKYU_VIEW_HEIGHT - 35), PIXELS(HAIKYU_VIEW_WIDTH), PIXELS(35)});
    haikyu_canvas_set_fill_style(ctx, (struct haikyu_paint){.kind = HAIKYU_PAINT_COLOR, .value.color = "#fff"});
    haikyu_canvas_set_font(ctx, "20px sans-serif");
    haikyu_canvas_set_text_align(ctx, "center");
    haikyu_canvas_set_text_baseline(ctx, "middle");
    haikyu_canvas_fill_text(ctx, hint, PIXELS(HAIKYU_VIEW_WIDTH / 2), PIXELS(HAIKYU_VIEW_HEIGHT - 18), NULL);
    haikyu_nnix_present();
}

int main(void)
{
    struct preview preview = {.dirty = true};
    preview.scene = (struct haikyu_scene){.entities = preview.entities, .capacity = TITLE};
    const struct haikyu_vec positions[] = {
        [COURT] = {PIXELS(HAIKYU_VIEW_WIDTH / 2), 0}, [NET] = {PIXELS(HAIKYU_VIEW_WIDTH / 2), 0},
        [BALL] = {PIXELS(HAIKYU_VIEW_WIDTH / 2), PIXELS(HAIKYU_VIEW_HEIGHT / 2)},
        [LEFT_PLAYER] = {PIXELS(HAIKYU_VIEW_WIDTH / 4), 0},
        [RIGHT_PLAYER] = {PIXELS(HAIKYU_VIEW_WIDTH * 3 / 4), 0},
    };
    for (unsigned i = 0; i < TITLE; ++i)
        haikyu_scene_register(&preview.scene, (struct haikyu_entity){
            .id = i, .definition = &preview_entities[i],
            .state = {.position = positions[i], .action = HAIKYU_ACTION_IDLE, .facing = i == RIGHT_PLAYER ? -1 : 1},
        });

    if (!haikyu_renderer_init(&preview.renderer, haikyu_document_get_element_by_id("gameCanvas"), preview.assets, TITLE))
        return 1;
    haikyu_effector_init(&preview.effector);
    haikyu_effector_resume(&preview.effector);
    haikyu_input_disable_double(&preview.input, HAIKYU_PLAYER_LEFT, HAIKYU_BUTTON_DOUBLE_UP, true);
    haikyu_add_event_listener(HAIKYU_WINDOW, HAIKYU_KEYDOWN, key_event, &preview, false);
    haikyu_add_event_listener(HAIKYU_WINDOW, HAIKYU_KEYUP, key_event, &preview, false);
    haikyu_frame_start(&preview.driver, preview_tick, preview_draw, &preview);
    load_next_image(&preview);
    haikyu_nnix_run();

    haikyu_frame_stop(&preview.driver);
    haikyu_remove_event_listener(HAIKYU_WINDOW, HAIKYU_KEYDOWN, key_event, &preview);
    haikyu_remove_event_listener(HAIKYU_WINDOW, HAIKYU_KEYUP, key_event, &preview);
    haikyu_renderer_destroy(&preview.renderer);
    if (preview.title_music)
        haikyu_audio_destroy(preview.title_music);
    if (preview.court_music)
        haikyu_audio_destroy(preview.court_music);
    haikyu_audio_buffer_destroy(preview.select_sound);
    haikyu_effector_destroy(&preview.effector);
    for (size_t i = 0; i < IMAGE_COUNT; ++i)
        haikyu_image_bitmap_destroy(preview.images[i]);
    return 0;
}
