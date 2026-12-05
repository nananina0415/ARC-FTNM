#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"
#include "backend.h"

enum { INPUT_INTERVAL_MS = 4 };

struct listener {
    enum haikyu_event_target target;
    enum haikyu_event_type type;
    haikyu_event_listener callback;
    void *data;
    bool once, removed;
    struct listener *next;
};

struct queued_job {
    struct haikyu_port_job job;
    struct queued_job *next;
};

struct animation {
    haikyu_animation_handle handle;
    haikyu_animation_callback callback;
    void *data;
    struct animation *next;
};

struct haikyu_window_debug haikyu_window_debug;
static struct listener *listeners;
static unsigned dispatch_depth;
static struct queued_job *jobs, **job_tail = &jobs;
static struct animation *animations, **animation_tail = &animations, *current_frame;
static haikyu_animation_handle last_animation;
static bool running;

static void remove_inactive_listeners(void)
{
    struct listener **link = &listeners;
    while (*link) {
        struct listener *listener = *link;
        if (listener->removed) {
            *link = listener->next;
            free(listener);
        } else {
            link = &listener->next;
        }
    }
}

void haikyu_add_event_listener(enum haikyu_event_target target, enum haikyu_event_type type,
                               haikyu_event_listener callback, void *user_data, bool once)
{
    struct listener **link = &listeners;
    while (*link) {
        struct listener *listener = *link;
        if (!listener->removed && listener->target == target && listener->type == type &&
            listener->callback == callback && listener->data == user_data)
            return;
        link = &listener->next;
    }
    struct listener *listener = malloc(sizeof *listener);
    if (listener) {
        *listener = (struct listener){.target = target, .type = type, .callback = callback, .data = user_data, .once = once};
        *link = listener;
    }
}

void haikyu_remove_event_listener(enum haikyu_event_target target, enum haikyu_event_type type,
                                  haikyu_event_listener callback, void *user_data)
{
    for (struct listener *listener = listeners; listener; listener = listener->next)
        if (listener->target == target && listener->type == type &&
            listener->callback == callback && listener->data == user_data)
            listener->removed = true;
    if (!dispatch_depth)
        remove_inactive_listeners();
}

void haikyu_prevent_default(struct haikyu_event *event)
{
    event->default_prevented = true;
}

static void dispatch(enum haikyu_event_target target, struct haikyu_event *event)
{
    ++dispatch_depth;
    for (struct listener *listener = listeners; listener;) {
        struct listener *next = listener->next;
        if (!listener->removed && listener->target == target && listener->type == event->type) {
            listener->removed = listener->once;
            listener->callback(event, listener->data);
        }
        listener = next;
    }
    if (--dispatch_depth == 0)
        remove_inactive_listeners();
}

void haikyu_port_pointer_down(haikyu_number x, haikyu_number y, bool right_button)
{
    struct haikyu_event event = {
        .type = HAIKYU_POINTERDOWN, .data.pointer = {.client_x = x, .client_y = y, .button = right_button ? 2 : 0},
    };
    dispatch(HAIKYU_DOCUMENT, &event);
    dispatch(HAIKYU_WINDOW, &event);
}

haikyu_animation_handle haikyu_request_animation_frame(haikyu_animation_callback callback, void *user_data)
{
    struct animation *animation = malloc(sizeof *animation);
    if (!animation)
        abort();
    if (++last_animation == 0)
        ++last_animation;
    *animation = (struct animation){.handle = last_animation, .callback = callback, .data = user_data};
    *animation_tail = animation;
    animation_tail = &animation->next;
    return animation->handle;
}

void haikyu_cancel_animation_frame(haikyu_animation_handle handle)
{
    for (struct animation *animation = animations; animation; animation = animation->next)
        if (animation->handle == handle)
            animation->callback = NULL;
    for (struct animation *animation = current_frame; animation; animation = animation->next)
        if (animation->handle == handle)
            animation->callback = NULL;
}

static void animate(haikyu_milliseconds now)
{
    current_frame = animations;
    animations = NULL;
    animation_tail = &animations;
    while (current_frame) {
        struct animation *animation = current_frame;
        current_frame = animation->next;
        if (animation->callback)
            animation->callback(now, animation->data);
        free(animation);
    }
}

void haikyu_port_defer(struct haikyu_port_job job)
{
    struct queued_job *entry = malloc(sizeof *entry);
    if (!entry)
        abort();
    *entry = (struct queued_job){.job = job};
    *job_tail = entry;
    job_tail = &entry->next;
}

void haikyu_port_cancel_image_event(const haikyu_html_image *image)
{
    struct queued_job **link = &jobs;
    while (*link) {
        struct queued_job *entry = *link;
        if (entry->job.kind == HAIKYU_JOB_IMAGE_EVENT && entry->job.result == image) {
            *link = entry->next;
            free(entry);
        } else {
            link = &entry->next;
        }
    }
    job_tail = link;
}

static void dispatch_job(void)
{
    struct queued_job *entry = jobs;
    jobs = entry->next;
    if (!jobs)
        job_tail = &jobs;
    struct haikyu_port_job job = entry->job;
    free(entry);
    switch (job.kind) {
    case HAIKYU_JOB_FETCH: job.callback.fetch(job.result, job.user_data); break;
    case HAIKYU_JOB_BLOB: job.callback.blob(job.result, job.user_data); break;
    case HAIKYU_JOB_BUFFER: job.callback.buffer(job.result, job.user_data); break;
    case HAIKYU_JOB_BITMAP: job.callback.bitmap(job.result, job.user_data); break;
    case HAIKYU_JOB_AUDIO: job.callback.audio(job.result, job.user_data); break;
    case HAIKYU_JOB_COMPLETE: job.callback.complete(job.success, job.user_data); break;
    case HAIKYU_JOB_IMAGE_EVENT: job.callback.image_event(job.result); break;
    }
}

static const struct panel_key {
    const char *code;
    unsigned key_code, location;
} panel_keys[HAIKYU_PANEL_KEY_COUNT] = {
    [HAIKYU_PANEL_LEFT] = {"KeyA", 65, 0},
    [HAIKYU_PANEL_RIGHT] = {"KeyD", 68, 0},
    [HAIKYU_PANEL_UP] = {"ArrowUp", 38, 0},
    [HAIKYU_PANEL_DOWN] = {"ArrowDown", 40, 0},
    [HAIKYU_PANEL_A] = {"KeyW", 87, 0},
    [HAIKYU_PANEL_B] = {"KeyS", 83, 0},
    [HAIKYU_PANEL_C] = {"ShiftLeft", 16, 1},
    [HAIKYU_PANEL_D] = {"KeyB", 66, 0},
    [HAIKYU_PANEL_W] = {"Enter", 13, 0},
    [HAIKYU_PANEL_X] = {"KeyX", 88, 0},
    [HAIKYU_PANEL_Y] = {"Tab", 9, 0},
    [HAIKYU_PANEL_Z] = {"KeyZ", 90, 0},
    [HAIKYU_PANEL_M] = {"Escape", 27, 0},
    [HAIKYU_PANEL_P] = {"KeyP", 80, 0},
};

enum haikyu_panel_key haikyu_port_panel_key(const struct haikyu_event *event)
{
    const char *code = event->data.keyboard.code;
    if (code)
        for (enum haikyu_panel_key key = HAIKYU_PANEL_LEFT; key < HAIKYU_PANEL_KEY_COUNT; ++key)
            if (strcmp(code, panel_keys[key].code) == 0)
                return key;
    return HAIKYU_PANEL_NONE;
}

static void poll_input(void)
{
    static unsigned previous;
    unsigned state = haikyu_backend_panel_state();
    unsigned changed = state ^ previous;
    previous = state;
    for (unsigned i = HAIKYU_PANEL_LEFT; i < HAIKYU_PANEL_KEY_COUNT; ++i) {
        const struct panel_key *key = &panel_keys[i];
        unsigned mask = HAIKYU_PANEL_BIT(i);
        if (!(changed & mask))
            continue;
        struct haikyu_event event = {
            .type = state & mask ? HAIKYU_KEYDOWN : HAIKYU_KEYUP,
            .data.keyboard = {key->code, key->key_code, key->location},
        };
        dispatch(HAIKYU_DOCUMENT, &event);
        dispatch(HAIKYU_WINDOW, &event);
    }
}

void haikyu_port_run(void)
{
    const haikyu_milliseconds frame_interval =
        (HAIKYU_MILLISECONDS_PER_SECOND * HAIKYU_NUMBER_ONE + HAIKYU_TICKS_PER_SECOND - 1) / HAIKYU_TICKS_PER_SECOND;
    haikyu_milliseconds input_at = 0, frame_at = 0;
    running = true;
    while (running) {
        haikyu_milliseconds now = haikyu_performance_now();
        if (now >= input_at) {
            input_at = now + INPUT_INTERVAL_MS * HAIKYU_NUMBER_ONE;
            poll_input();
        }
        if (!running)
            break;
        haikyu_port_audio_update(now);
        if (jobs)
            dispatch_job();
        now = haikyu_performance_now();
        if (animations && now >= frame_at) {
            frame_at = now + frame_interval;
            animate(now);
        }
        if (!jobs)
            haikyu_backend_idle();
    }
}

void haikyu_port_stop(void)
{
    running = false;
}

void haikyu_console_warn(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fprintf(stderr, "\n");
}
