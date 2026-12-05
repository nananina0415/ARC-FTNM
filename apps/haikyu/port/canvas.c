#include <stdlib.h>
#include <string.h>
#include "backend.h"
#include "physics.h"
#include "haikyu_font.h"

typedef haikyu_number fixed;
enum { ONE = HAIKYU_NUMBER_ONE, HALF = ONE / 2, CHANNEL_MAX = 255, RGB = HAIKYU_RGB_CHANNELS, RGBA = 4 };

struct color { uint8_t r, g, b, a; };
struct transform { fixed a, b, c, d, e, f; };
struct stop { fixed offset; struct color color; };

struct haikyu_canvas_gradient {
    unsigned references;
    bool radial;
    struct transform inverse;
    struct haikyu_vec first, last;
    fixed r0, r1;
    struct stop *stops;
    size_t count;
};

struct paint { struct color color; haikyu_canvas_gradient *gradient; };
enum text_align { TEXT_LEFT, TEXT_CENTER, TEXT_RIGHT };
enum text_baseline { TEXT_ALPHABETIC, TEXT_TOP, TEXT_MIDDLE, TEXT_BOTTOM };
enum line_cap { CAP_BUTT, CAP_ROUND, CAP_SQUARE };

struct canvas_state {
    struct transform transform;
    struct paint fill, stroke;
    fixed opacity, line_width, font_size;
    enum text_align align;
    enum text_baseline baseline;
    enum line_cap cap;
    fixed dash[16];
    size_t dash_count;
};

struct path_point {
    struct haikyu_vec point;
    bool move, close;
};

struct haikyu_canvas_context {
    haikyu_canvas *canvas;
    struct canvas_state state;
    struct canvas_state *saved;
    size_t saved_count, saved_capacity;
    struct path_point *path;
    size_t path_count, path_capacity;
};

struct haikyu_canvas {
    bool on_screen;
    int left, top;
    unsigned style_width, style_height;
    haikyu_image_bitmap surface;
    haikyu_canvas_context context;
};

enum { ROW_WORDS = HAIKYU_SCREEN_WIDTH * RGB / sizeof(uint64_t) };
_Static_assert(HAIKYU_SCREEN_WIDTH * RGB % sizeof(uint64_t) == 0, "RGB row alignment");

union framebuffer {
    uint8_t pixels[HAIKYU_SCREEN_HEIGHT][HAIKYU_SCREEN_WIDTH][RGB];
    uint64_t words[HAIKYU_SCREEN_HEIGHT][ROW_WORDS];
};

static union framebuffer framebuffers[HAIKYU_FRAME_BUFFER_COUNT] __attribute__((aligned(HAIKYU_BUFFER_ALIGN)));
static union framebuffer *background;
static unsigned draw_buffer;
static haikyu_canvas game_canvas;

static struct haikyu_vec transform_point(struct transform t, struct haikyu_vec p)
{
    return (struct haikyu_vec){haikyu_multiply(p.x, t.a) + haikyu_multiply(p.y, t.c) + t.e,
                               haikyu_multiply(p.x, t.b) + haikyu_multiply(p.y, t.d) + t.f};
}

static bool invert(struct transform t, struct transform *inverse)
{
    fixed determinant = haikyu_multiply(t.a, t.d) - haikyu_multiply(t.b, t.c);
    if (!determinant)
        return false;
    *inverse = (struct transform){
        haikyu_ratio(t.d, determinant), haikyu_ratio(-t.b, determinant),
        haikyu_ratio(-t.c, determinant), haikyu_ratio(t.a, determinant), 0, 0,
    };
    struct haikyu_vec origin = transform_point(*inverse, (struct haikyu_vec){-t.e, -t.f});
    inverse->e = origin.x;
    inverse->f = origin.y;
    return true;
}

static fixed parse_decimal(const char **text)
{
    const char *p = *text;
    while (*p == ' ' || *p == ',')
        ++p;
    int whole = 0, fractional = 0, divisor = 1;
    while (*p >= '0' && *p <= '9') {
        if (whole < INT16_MAX / 10)
            whole = whole * 10 + (*p - '0');
        ++p;
    }
    if (*p == '.') {
        ++p;
        while (*p >= '0' && *p <= '9') {
            if (divisor < 100000) {
                fractional = fractional * 10 + (*p - '0');
                divisor *= 10;
            }
            ++p;
        }
    }
    *text = p;
    return whole * ONE + haikyu_ratio(fractional, divisor);
}

static int hex(unsigned char ch)
{
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    ch |= 32;
    return ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : 0;
}

static uint8_t component(fixed value)
{
    if (value < 0)
        return 0;
    return value >= CHANNEL_MAX * ONE ? CHANNEL_MAX : (value + HALF) / ONE;
}

static struct color css_color(const char *text)
{
    struct color color = {0, 0, 0, CHANNEL_MAX};
    if (text[0] == '#') {
        size_t digits = strlen(++text);
        if (digits == 3 || digits == 4)
            return (struct color){hex(text[0]) * 17, hex(text[1]) * 17, hex(text[2]) * 17,
                                  digits == 4 ? hex(text[3]) * 17 : CHANNEL_MAX};
        if (digits == 6 || digits == 8)
            return (struct color){hex(text[0]) * 16 + hex(text[1]), hex(text[2]) * 16 + hex(text[3]),
                                  hex(text[4]) * 16 + hex(text[5]),
                                  digits == 8 ? hex(text[6]) * 16 + hex(text[7]) : CHANNEL_MAX};
    } else if (strncmp(text, "rgb", 3) == 0) {
        bool alpha = text[3] == 'a';
        const char *p = strchr(text, '(');
        if (p) {
            ++p;
            color.r = component(parse_decimal(&p));
            color.g = component(parse_decimal(&p));
            color.b = component(parse_decimal(&p));
            if (alpha)
                color.a = component((int64_t)parse_decimal(&p) * CHANNEL_MAX);
        }
    } else if (strcmp(text, "white") == 0) {
        color = (struct color){CHANNEL_MAX, CHANNEL_MAX, CHANNEL_MAX, CHANNEL_MAX};
    } else if (strcmp(text, "transparent") == 0) {
        color.a = 0;
    }
    return color;
}

void haikyu_canvas_gradient_destroy(haikyu_canvas_gradient *gradient)
{
    if (gradient && --gradient->references == 0) {
        free(gradient->stops);
        free(gradient);
    }
}

static void release_state(struct canvas_state *state)
{
    haikyu_canvas_gradient_destroy(state->fill.gradient);
    haikyu_canvas_gradient_destroy(state->stroke.gradient);
}

static void reset_context(haikyu_canvas *canvas)
{
    haikyu_canvas_context *ctx = &canvas->context;
    release_state(&ctx->state);
    while (ctx->saved_count)
        release_state(&ctx->saved[--ctx->saved_count]);
    ctx->canvas = canvas;
    ctx->path_count = 0;
    ctx->state = (struct canvas_state){
        .transform = {ONE, 0, 0, ONE, 0, 0}, .opacity = ONE,
        .fill.color.a = CHANNEL_MAX, .stroke.color.a = CHANNEL_MAX, .line_width = ONE, .font_size = 10 * ONE,
    };
}

haikyu_canvas *haikyu_document_get_element_by_id(const char *id)
{
    if (strcmp(id, "gameCanvas") != 0)
        return NULL;
    if (!game_canvas.on_screen) {
        game_canvas.on_screen = true;
        haikyu_canvas_set_size(&game_canvas, HAIKYU_PICTURE_WIDTH, HAIKYU_PICTURE_HEIGHT);
    }
    return &game_canvas;
}

struct haikyu_window_metrics haikyu_window_get_metrics(void)
{
    return (struct haikyu_window_metrics){HAIKYU_PICTURE_WIDTH, HAIKYU_PICTURE_HEIGHT, ONE};
}

haikyu_canvas *haikyu_offscreen_canvas_create(unsigned width, unsigned height)
{
    haikyu_canvas *canvas = malloc(sizeof *canvas);
    if (!canvas)
        return NULL;
    *canvas = (haikyu_canvas){.on_screen = false};
    haikyu_canvas_set_size(canvas, width, height);
    if (canvas->surface.size.width != width || canvas->surface.size.height != height) {
        free(canvas);
        return NULL;
    }
    return canvas;
}

void haikyu_offscreen_canvas_destroy(haikyu_canvas *canvas)
{
    if (!canvas || canvas->on_screen)
        return;
    reset_context(canvas);
    free(canvas->context.path);
    free(canvas->context.saved);
    free(canvas->surface.pixels);
    free(canvas);
}

haikyu_canvas_context *haikyu_canvas_get_context_2d(haikyu_canvas *canvas)
{
    return canvas ? &canvas->context : NULL;
}

struct haikyu_size haikyu_canvas_get_size(const haikyu_canvas *canvas) { return canvas->surface.size; }

void haikyu_canvas_set_size(haikyu_canvas *canvas, unsigned width, unsigned height)
{
    if (canvas->on_screen) {
        if (width > HAIKYU_PICTURE_WIDTH)
            width = HAIKYU_PICTURE_WIDTH;
        if (height > HAIKYU_PICTURE_HEIGHT)
            height = HAIKYU_PICTURE_HEIGHT;
        canvas->left = HAIKYU_PICTURE_LEFT + (HAIKYU_PICTURE_WIDTH - width) / 2;
        canvas->top = HAIKYU_PICTURE_TOP + (HAIKYU_PICTURE_HEIGHT - height) / 2;
    } else {
        if (width > INT16_MAX || height > INT16_MAX)
            return;
        size_t bytes = (size_t)width * height * RGBA;
        uint8_t *new_pixels = bytes ? malloc(bytes) : NULL;
        if (bytes && !new_pixels)
            return;
        if (bytes)
            memset(new_pixels, 0, bytes);
        free(canvas->surface.pixels);
        canvas->surface.pixels = new_pixels;
    }
    canvas->surface.size = (struct haikyu_size){width, height};
    canvas->style_width = width;
    canvas->style_height = height;
    reset_context(canvas);
}

void haikyu_canvas_set_style_size(haikyu_canvas *canvas, const char *width, const char *height)
{
    canvas->style_width = (parse_decimal(&width) + (int64_t)HALF) / ONE;
    canvas->style_height = (parse_decimal(&height) + (int64_t)HALF) / ONE;
}

struct haikyu_rect haikyu_canvas_get_bounding_client_rect(const haikyu_canvas *canvas)
{
    return (struct haikyu_rect){canvas->left * ONE, canvas->top * ONE, canvas->style_width * ONE, canvas->style_height * ONE};
}

const haikyu_image_bitmap *haikyu_port_canvas_image(const haikyu_canvas *canvas)
{
    return canvas && !canvas->on_screen && canvas->surface.pixels ? &canvas->surface : NULL;
}

unsigned haikyu_port_draw_buffer_index(void)
{
    return draw_buffer;
}

void haikyu_port_present(void)
{
    if (haikyu_backend_present(framebuffers[draw_buffer].pixels))
        draw_buffer = (draw_buffer + 1) % HAIKYU_FRAME_BUFFER_COUNT;
}

static void copy_background_rows(union framebuffer *destination, const union framebuffer *source,
                                 int top, int bottom, size_t start, size_t end)
{
    size_t first_word = (start + sizeof(uint64_t) - 1) / sizeof(uint64_t);
    size_t last_word = end / sizeof(uint64_t);
    size_t head_end = first_word * sizeof(uint64_t);
    if (head_end > end)
        head_end = end;
    size_t tail_start = last_word * sizeof(uint64_t);
    if (tail_start < head_end)
        tail_start = head_end;

    /* 영역 밖의 픽셀을 보존하기 위해 8바이트 경계에 맞지 않는 양끝은 따로 복사한다. */
    for (int y = top; y < bottom; ++y) {
        uint8_t *dst = (uint8_t *)destination->words[y];
        const uint8_t *src = (const uint8_t *)source->words[y];
        if (start < head_end)
            memcpy(dst + start, src + start, head_end - start);
        for (size_t x = first_word; x < last_word; ++x)
            destination->words[y][x] = source->words[y][x];
        if (tail_start < end)
            memcpy(dst + tail_start, src + tail_start, end - tail_start);
        if ((y & 31) == 0)
            haikyu_port_audio_update(haikyu_performance_now());
    }
}

static void copy_background(union framebuffer *destination, const union framebuffer *source)
{
    /* 캔버스 위아래의 레터박스는 두 출력 버퍼에서 검은색으로 유지한다. */
    int bottom = game_canvas.top + game_canvas.surface.size.height;
    copy_background_rows(destination, source, game_canvas.top, bottom, 0, sizeof source->words[0]);
}

bool haikyu_port_capture_background(void)
{
    if (!background)
        background = malloc(sizeof *background);
    if (!background)
        return false;
    copy_background(background, &framebuffers[draw_buffer]);
    return true;
}

void haikyu_port_restore_background(void)
{
    copy_background(&framebuffers[draw_buffer], background);
}

void haikyu_port_release_background(void)
{
    free(background);
    background = NULL;
}

static void set_paint(struct paint *paint, struct haikyu_paint source)
{
    haikyu_canvas_gradient *gradient = source.kind == HAIKYU_PAINT_GRADIENT ?
                                      (haikyu_canvas_gradient *)source.value.gradient : NULL;
    if (gradient)
        ++gradient->references;
    haikyu_canvas_gradient_destroy(paint->gradient);
    paint->gradient = gradient;
    if (source.kind == HAIKYU_PAINT_COLOR)
        paint->color = css_color(source.value.color);
}

void haikyu_canvas_set_fill_style(haikyu_canvas_context *ctx, struct haikyu_paint paint) { set_paint(&ctx->state.fill, paint); }
void haikyu_canvas_set_stroke_style(haikyu_canvas_context *ctx, struct haikyu_paint paint) { set_paint(&ctx->state.stroke, paint); }

void haikyu_canvas_set_global_alpha(haikyu_canvas_context *ctx, fixed alpha)
{
    if (alpha >= 0 && alpha <= ONE)
        ctx->state.opacity = alpha;
}

void haikyu_canvas_set_line_width(haikyu_canvas_context *ctx, fixed width)
{
    if (width > 0)
        ctx->state.line_width = width;
}

void haikyu_canvas_set_line_cap(haikyu_canvas_context *ctx, const char *cap)
{
    ctx->state.cap = strcmp(cap, "round") == 0 ? CAP_ROUND :
                     strcmp(cap, "square") == 0 ? CAP_SQUARE : CAP_BUTT;
}

void haikyu_canvas_set_font(haikyu_canvas_context *ctx, const char *font)
{
    while (*font) {
        if (*font >= '0' && *font <= '9') {
            fixed size = parse_decimal(&font);
            if (size > 0 && strncmp(font, "px", 2) == 0) {
                ctx->state.font_size = size;
                return;
            }
        } else {
            ++font;
        }
    }
}

void haikyu_canvas_set_text_align(haikyu_canvas_context *ctx, const char *align)
{
    ctx->state.align = strcmp(align, "center") == 0 ? TEXT_CENTER :
        strcmp(align, "right") == 0 || strcmp(align, "end") == 0 ? TEXT_RIGHT : TEXT_LEFT;
}

void haikyu_canvas_set_text_baseline(haikyu_canvas_context *ctx, const char *baseline)
{
    ctx->state.baseline = strcmp(baseline, "top") == 0 || strcmp(baseline, "hanging") == 0 ? TEXT_TOP :
        strcmp(baseline, "middle") == 0 ? TEXT_MIDDLE :
        strcmp(baseline, "bottom") == 0 || strcmp(baseline, "ideographic") == 0 ? TEXT_BOTTOM : TEXT_ALPHABETIC;
}

void haikyu_canvas_save(haikyu_canvas_context *ctx)
{
    if (ctx->saved_count == ctx->saved_capacity) {
        size_t capacity = ctx->saved_capacity ? ctx->saved_capacity * 2 : 4;
        struct canvas_state *saved = realloc(ctx->saved, capacity * sizeof *saved);
        if (!saved)
            abort();
        ctx->saved = saved;
        ctx->saved_capacity = capacity;
    }
    if (ctx->state.fill.gradient)
        ++ctx->state.fill.gradient->references;
    if (ctx->state.stroke.gradient)
        ++ctx->state.stroke.gradient->references;
    ctx->saved[ctx->saved_count++] = ctx->state;
}

void haikyu_canvas_restore(haikyu_canvas_context *ctx)
{
    if (ctx->saved_count) {
        release_state(&ctx->state);
        ctx->state = ctx->saved[--ctx->saved_count];
    }
}

void haikyu_canvas_set_transform(haikyu_canvas_context *ctx, fixed a, fixed b, fixed c, fixed d, fixed e, fixed f)
{
    ctx->state.transform = (struct transform){a, b, c, d, e, f};
}

void haikyu_canvas_translate(haikyu_canvas_context *ctx, fixed x, fixed y)
{
    struct haikyu_vec offset = transform_point(ctx->state.transform, (struct haikyu_vec){x, y});
    ctx->state.transform.e = offset.x;
    ctx->state.transform.f = offset.y;
}

void haikyu_canvas_scale(haikyu_canvas_context *ctx, fixed x, fixed y)
{
    struct transform *t = &ctx->state.transform;
    t->a = haikyu_multiply(t->a, x);
    t->b = haikyu_multiply(t->b, x);
    t->c = haikyu_multiply(t->c, y);
    t->d = haikyu_multiply(t->d, y);
}

void haikyu_canvas_rotate(haikyu_canvas_context *ctx, fixed radians)
{
    struct haikyu_vec direction = haikyu_angle_direction(radians);
    struct transform t = ctx->state.transform;
    t.e = t.f = 0;
    struct haikyu_vec x = transform_point(t, direction);
    struct haikyu_vec y = transform_point(t, (struct haikyu_vec){-direction.y, direction.x});
    ctx->state.transform.a = x.x;
    ctx->state.transform.b = x.y;
    ctx->state.transform.c = y.x;
    ctx->state.transform.d = y.y;
}

static uint8_t *pixel_address(haikyu_canvas *canvas, int x, int y)
{
    if (canvas->on_screen)
        return framebuffers[draw_buffer].pixels[canvas->top + y][canvas->left + x];
    return canvas->surface.pixels + ((size_t)y * canvas->surface.size.width + x) * RGBA;
}

static inline void blend(uint8_t *pixel, bool screen, struct color color, unsigned alpha)
{
    if (!alpha)
        return;
    if (alpha == CHANNEL_MAX) {
        pixel[0] = color.r;
        pixel[1] = color.g;
        pixel[2] = color.b;
        if (!screen)
            pixel[3] = CHANNEL_MAX;
        return;
    }
    unsigned destination_alpha = screen ? CHANNEL_MAX : pixel[3];
    unsigned remainder = (destination_alpha * (CHANNEL_MAX - alpha) + CHANNEL_MAX / 2) / CHANNEL_MAX;
    unsigned result_alpha = alpha + remainder;
    pixel[0] = (color.r * alpha + pixel[0] * remainder + result_alpha / 2) / result_alpha;
    pixel[1] = (color.g * alpha + pixel[1] * remainder + result_alpha / 2) / result_alpha;
    pixel[2] = (color.b * alpha + pixel[2] * remainder + result_alpha / 2) / result_alpha;
    if (!screen)
        pixel[3] = result_alpha;
}

static struct haikyu_vec difference(struct haikyu_vec a, struct haikyu_vec b)
{
    return (struct haikyu_vec){a.x - b.x, a.y - b.y};
}

static int64_t dot(struct haikyu_vec a, struct haikyu_vec b)
{
    return (int64_t)a.x * b.x + (int64_t)a.y * b.y;
}

static fixed fraction(int64_t value, int64_t total)
{
    if (value <= 0 || total <= 0)
        return 0;
    if (value >= total)
        return ONE;
    while (value > INT64_MAX / ONE) {
        value /= 2;
        total /= 2;
    }
    return haikyu_ratio(value, total);
}

static haikyu_canvas_gradient *make_gradient(haikyu_canvas_context *ctx, struct haikyu_vec first,
                                             struct haikyu_vec last, fixed r0, fixed r1, bool radial)
{
    struct transform inverse;
    if (!invert(ctx->state.transform, &inverse))
        return NULL;
    haikyu_canvas_gradient *gradient = malloc(sizeof *gradient);
    if (gradient) {
        *gradient = (haikyu_canvas_gradient){
            .references = 1, .radial = radial, .inverse = inverse, .first = first, .last = last, .r0 = r0, .r1 = r1,
        };
    }
    return gradient;
}

haikyu_canvas_gradient *haikyu_canvas_create_linear_gradient(haikyu_canvas_context *ctx,
    fixed x0, fixed y0, fixed x1, fixed y1)
{
    return make_gradient(ctx, (struct haikyu_vec){x0, y0}, (struct haikyu_vec){x1, y1}, 0, 0, false);
}

haikyu_canvas_gradient *haikyu_canvas_create_radial_gradient(haikyu_canvas_context *ctx,
    fixed x0, fixed y0, fixed r0, fixed x1, fixed y1, fixed r1)
{
    if (r0 < 0 || r1 < 0)
        return NULL;
    return make_gradient(ctx, (struct haikyu_vec){x0, y0}, (struct haikyu_vec){x1, y1}, r0, r1, true);
}

void haikyu_canvas_gradient_add_color_stop(haikyu_canvas_gradient *gradient, fixed offset, const char *color)
{
    if (!gradient || offset < 0 || offset > ONE)
        return;
    struct stop *stops = realloc(gradient->stops, (gradient->count + 1) * sizeof *stops);
    if (!stops)
        return;
    gradient->stops = stops;
    size_t i = gradient->count++;
    while (i && stops[i - 1].offset > offset) {
        stops[i] = stops[i - 1];
        --i;
    }
    stops[i] = (struct stop){offset, css_color(color)};
}

static fixed radial_fraction(const haikyu_canvas_gradient *gradient, struct haikyu_vec point, struct haikyu_vec axis)
{
    if (gradient->r1 < gradient->r0) {
        haikyu_canvas_gradient reversed = *gradient;
        reversed.first = gradient->last;
        reversed.last = gradient->first;
        reversed.r0 = gradient->r1;
        reversed.r1 = gradient->r0;
        return ONE - radial_fraction(&reversed, point, (struct haikyu_vec){-axis.x, -axis.y});
    }
    if (haikyu_point_in_circle(point, gradient->first, gradient->r0))
        return 0;
    if (!haikyu_point_in_circle(point, gradient->last, gradient->r1))
        return ONE;
    if (!axis.x && !axis.y) {
        fixed distance = haikyu_vec_length(difference(point, gradient->first));
        return fraction(distance - gradient->r0, gradient->r1 - gradient->r0);
    }
    /* 배구 UI의 두 원은 안쪽 원을 포함하며, 색 보간에 필요한 8비트 정밀도까지 좁힌다. */
    fixed left = 0, right = ONE;
    while (right - left > ONE / (CHANNEL_MAX + 1)) {
        fixed middle = (left + right) / 2;
        struct haikyu_vec center = haikyu_vec_add(gradient->first, haikyu_vec_scale(axis, middle));
        fixed radius = gradient->r0 + haikyu_multiply(gradient->r1 - gradient->r0, middle);
        if (haikyu_point_in_circle(point, center, radius))
            right = middle;
        else
            left = middle;
    }
    return right;
}

static struct color paint_color(const struct paint *paint, int x, int y)
{
    const haikyu_canvas_gradient *gradient = paint->gradient;
    if (!gradient)
        return paint->color;
    if (!gradient->count)
        return (struct color){0, 0, 0, 0};
    struct haikyu_vec point = transform_point(gradient->inverse, (struct haikyu_vec){x * ONE + HALF, y * ONE + HALF});
    struct haikyu_vec axis = difference(gradient->last, gradient->first);
    fixed t = gradient->radial ? radial_fraction(gradient, point, axis) :
                                fraction(dot(difference(point, gradient->first), axis), dot(axis, axis));
    size_t after = 0;
    while (after < gradient->count && gradient->stops[after].offset <= t)
        ++after;
    if (after == 0)
        return gradient->stops[0].color;
    const struct stop *a = &gradient->stops[after - 1];
    if (after == gradient->count)
        return a->color;
    const struct stop *b = &gradient->stops[after];
    fixed w = fraction(t - a->offset, b->offset - a->offset);
    return (struct color){
        a->color.r + haikyu_multiply(b->color.r - a->color.r, w),
        a->color.g + haikyu_multiply(b->color.g - a->color.g, w),
        a->color.b + haikyu_multiply(b->color.b - a->color.b, w),
        a->color.a + haikyu_multiply(b->color.a - a->color.a, w),
    };
}

static int pixel_start(fixed coordinate)
{
    return ((int64_t)coordinate + HALF - 1) >> HAIKYU_FRACTION_BITS;
}

static int clipped(int x, unsigned limit)
{
    if (x < 0)
        return 0;
    return (unsigned)x > limit ? (int)limit : x;
}

static void span(haikyu_canvas_context *ctx, int y, int left, int right, const struct paint *paint)
{
    haikyu_canvas *canvas = ctx->canvas;
    left = clipped(left, canvas->surface.size.width);
    right = clipped(right, canvas->surface.size.width);
    if (left >= right)
        return;
    uint8_t *pixel = pixel_address(canvas, left, y);
    unsigned channels = canvas->on_screen ? RGB : RGBA;
    if (!paint) {
        memset(pixel, 0, (right - left) * channels);
        return;
    }
    unsigned opacity = ctx->state.opacity;
    const haikyu_canvas_gradient *gradient = paint->gradient;
    /* 세로 그라데이션에서 변환된 y가 일정하면 줄 전체가 같은 색이다. */
    if (!gradient || (!gradient->radial && !gradient->inverse.b && gradient->first.x == gradient->last.x)) {
        struct color color = paint_color(paint, left, y);
        unsigned alpha = (color.a * opacity + HALF) >> HAIKYU_FRACTION_BITS;
        for (int x = left; x < right; ++x, pixel += channels)
            blend(pixel, canvas->on_screen, color, alpha);
        return;
    }
    for (int x = left; x < right; ++x, pixel += channels) {
        struct color color = paint_color(paint, x, y);
        blend(pixel, canvas->on_screen, color, (color.a * opacity + HALF) >> HAIKYU_FRACTION_BITS);
    }
}

struct crossing { fixed x; int direction; };

static void add_crossing(struct crossing *crossings, size_t *count, struct haikyu_vec a, struct haikyu_vec b, fixed y)
{
    if ((a.y > y) == (b.y > y))
        return;
    struct crossing crossing = {
        a.x + (int64_t)(b.x - a.x) * (y - a.y) / (b.y - a.y),
        b.y > a.y ? 1 : -1,
    };
    size_t i = (*count)++;
    while (i && crossings[i - 1].x > crossing.x) {
        crossings[i] = crossings[i - 1];
        --i;
    }
    crossings[i] = crossing;
}

static void fill_path(haikyu_canvas_context *ctx, const struct path_point *path, size_t count, const struct paint *paint)
{
    if (count < 3)
        return;
    fixed top = path[0].point.y, bottom = top;
    for (size_t i = 1; i < count; ++i) {
        if (path[i].point.y < top)
            top = path[i].point.y;
        if (path[i].point.y > bottom)
            bottom = path[i].point.y;
    }
    struct crossing local[8];
    struct crossing *crossings = count <= sizeof local / sizeof *local ? local : malloc(count * sizeof *crossings);
    if (!crossings)
        return;
    unsigned height = ctx->canvas->surface.size.height;
    int end = clipped(pixel_start(bottom), height);
    for (int y = clipped(pixel_start(top), height); y < end; ++y) {
        size_t found = 0, first = 0;
        fixed scan = y * ONE + HALF;
        for (size_t i = 1; i <= count; ++i) {
            if (i == count || path[i].move) {
                add_crossing(crossings, &found, path[i - 1].point, path[first].point, scan);
                first = i;
            } else {
                add_crossing(crossings, &found, path[i - 1].point, path[i].point, scan);
            }
        }
        int winding = 0;
        for (size_t i = 0; i + 1 < found; ++i) {
            winding += crossings[i].direction;
            if (winding)
                span(ctx, y, pixel_start(crossings[i].x), pixel_start(crossings[i + 1].x), paint);
        }
    }
    if (crossings != local)
        free(crossings);
}

static void append_point(haikyu_canvas_context *ctx, struct haikyu_vec point, bool move, bool close)
{
    if (ctx->path_count == ctx->path_capacity) {
        size_t capacity = ctx->path_capacity ? ctx->path_capacity * 2 : 32;
        struct path_point *path = realloc(ctx->path, capacity * sizeof *path);
        if (!path)
            abort();
        ctx->path = path;
        ctx->path_capacity = capacity;
    }
    ctx->path[ctx->path_count++] = (struct path_point){point, move, close};
}

void haikyu_canvas_begin_path(haikyu_canvas_context *ctx) { ctx->path_count = 0; }

void haikyu_canvas_move_to(haikyu_canvas_context *ctx, fixed x, fixed y)
{
    append_point(ctx, transform_point(ctx->state.transform, (struct haikyu_vec){x, y}), true, false);
}

void haikyu_canvas_line_to(haikyu_canvas_context *ctx, fixed x, fixed y)
{
    append_point(ctx, transform_point(ctx->state.transform, (struct haikyu_vec){x, y}), ctx->path_count == 0, false);
}

static void corners(struct transform transform, struct haikyu_rect rect, struct path_point path[4])
{
    fixed x = rect.left, y = rect.top, r = rect.left + rect.width, b = rect.top + rect.height;
    path[0] = (struct path_point){transform_point(transform, (struct haikyu_vec){x, y}), true, false};
    path[1] = (struct path_point){transform_point(transform, (struct haikyu_vec){r, y}), false, false};
    path[2] = (struct path_point){transform_point(transform, (struct haikyu_vec){r, b}), false, false};
    path[3] = (struct path_point){transform_point(transform, (struct haikyu_vec){x, b}), false, true};
}

struct pixel_bounds { int left, top, right, bottom; };

static struct pixel_bounds clipped_rect(const haikyu_canvas_context *ctx, struct haikyu_rect rect)
{
    struct path_point path[4];
    corners(ctx->state.transform, rect, path);
    fixed left = path[0].point.x, right = left, top = path[0].point.y, bottom = top;
    for (size_t i = 1; i < 4; ++i) {
        struct haikyu_vec p = path[i].point;
        if (p.x < left) left = p.x;
        if (p.x > right) right = p.x;
        if (p.y < top) top = p.y;
        if (p.y > bottom) bottom = p.y;
    }
    struct haikyu_size size = ctx->canvas->surface.size;
    return (struct pixel_bounds){
        .left = clipped(pixel_start(left), size.width),
        .top = clipped(pixel_start(top), size.height),
        .right = clipped(pixel_start(right), size.width),
        .bottom = clipped(pixel_start(bottom), size.height),
    };
}

void haikyu_port_restore_background_region(const haikyu_canvas_context *ctx, struct haikyu_rect region)
{
    const haikyu_canvas *canvas = ctx->canvas;
    if (!background || !canvas->on_screen || region.width <= 0 || region.height <= 0)
        return;
    struct pixel_bounds bounds = clipped_rect(ctx, region);
    if (bounds.left >= bounds.right || bounds.top >= bounds.bottom)
        return;
    copy_background_rows(&framebuffers[draw_buffer], background,
                         canvas->top + bounds.top, canvas->top + bounds.bottom,
                         (canvas->left + bounds.left) * RGB, (canvas->left + bounds.right) * RGB);
}

void haikyu_canvas_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect)
{
    struct path_point path[4];
    corners(ctx->state.transform, rect, path);
    for (size_t i = 0; i < 4; ++i)
        append_point(ctx, path[i].point, path[i].move, path[i].close);
}

static void ellipse_points(haikyu_canvas_context *ctx, struct haikyu_vec center, fixed rx, fixed ry,
                           fixed rotation, fixed start, fixed sweep, bool move)
{
    enum { CIRCLE_SEGMENTS = 48 };
    unsigned steps = ((int64_t)(sweep < 0 ? -sweep : sweep) * CIRCLE_SEGMENTS + HAIKYU_TWO_PI - 1) / HAIKYU_TWO_PI;
    if (!steps)
        steps = 1;
    struct haikyu_vec rot = haikyu_angle_direction(rotation);
    for (unsigned i = 0; i <= steps; ++i) {
        struct haikyu_vec unit = haikyu_angle_direction(start + (int64_t)sweep * i / steps);
        fixed x = haikyu_multiply(unit.x, rx);
        fixed y = haikyu_multiply(unit.y, ry);
        struct haikyu_vec point = {
            center.x + haikyu_multiply(x, rot.x) - haikyu_multiply(y, rot.y),
            center.y + haikyu_multiply(x, rot.y) + haikyu_multiply(y, rot.x),
        };
        append_point(ctx, transform_point(ctx->state.transform, point), i == 0 && (move || !ctx->path_count), false);
    }
}

void haikyu_canvas_round_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect, fixed radius)
{
    if (radius <= 0 || rect.width <= 0 || rect.height <= 0) {
        haikyu_canvas_rect(ctx, rect);
        return;
    }
    fixed limit = (rect.width < rect.height ? rect.width : rect.height) / 2;
    if (radius > limit)
        radius = limit;
    fixed left = rect.left + radius, right = rect.left + rect.width - radius;
    fixed top = rect.top + radius, bottom = rect.top + rect.height - radius;
    ellipse_points(ctx, (struct haikyu_vec){right, top}, radius, radius, 0, -HAIKYU_HALF_PI, HAIKYU_HALF_PI, true);
    ellipse_points(ctx, (struct haikyu_vec){right, bottom}, radius, radius, 0, 0, HAIKYU_HALF_PI, false);
    ellipse_points(ctx, (struct haikyu_vec){left, bottom}, radius, radius, 0, HAIKYU_HALF_PI, HAIKYU_HALF_PI, false);
    ellipse_points(ctx, (struct haikyu_vec){left, top}, radius, radius, 0, HAIKYU_PI, HAIKYU_HALF_PI, false);
    ctx->path[ctx->path_count - 1].close = true;
}

void haikyu_canvas_ellipse(haikyu_canvas_context *ctx, fixed x, fixed y, fixed rx, fixed ry, fixed rotation,
                           fixed start, fixed end, bool counterclockwise)
{
    if (rx < 0 || ry < 0)
        return;
    int64_t sweep = (int64_t)end - start;
    if (counterclockwise) {
        if (sweep <= -HAIKYU_TWO_PI)
            sweep = -HAIKYU_TWO_PI;
        else if (sweep > 0)
            sweep = sweep % HAIKYU_TWO_PI - HAIKYU_TWO_PI;
    } else if (sweep >= HAIKYU_TWO_PI) {
        sweep = HAIKYU_TWO_PI;
    } else if (sweep < 0) {
        sweep = sweep % HAIKYU_TWO_PI + HAIKYU_TWO_PI;
    }
    ellipse_points(ctx, (struct haikyu_vec){x, y}, rx, ry, rotation, start % HAIKYU_TWO_PI, sweep, false);
}

void haikyu_canvas_arc(haikyu_canvas_context *ctx, fixed x, fixed y, fixed radius, fixed start,
                       fixed end, bool counterclockwise)
{
    haikyu_canvas_ellipse(ctx, x, y, radius, radius, 0, start, end, counterclockwise);
}

void haikyu_canvas_fill(haikyu_canvas_context *ctx)
{
    fill_path(ctx, ctx->path, ctx->path_count, &ctx->state.fill);
}

static void draw_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect, const struct paint *paint)
{
    struct path_point path[4];
    struct transform transform = ctx->state.transform;
    corners(transform, rect, path);
    if (transform.b || transform.c) {
        fill_path(ctx, path, 4, paint);
        return;
    }
    struct haikyu_vec a = path[0].point, b = path[2].point;
    int left = pixel_start(a.x < b.x ? a.x : b.x), right = pixel_start(a.x > b.x ? a.x : b.x);
    unsigned height = ctx->canvas->surface.size.height;
    int top = clipped(pixel_start(a.y < b.y ? a.y : b.y), height);
    int bottom = clipped(pixel_start(a.y > b.y ? a.y : b.y), height);
    for (int y = top; y < bottom; ++y)
        span(ctx, y, left, right, paint);
}

void haikyu_canvas_clear_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect) { draw_rect(ctx, rect, NULL); }
void haikyu_canvas_fill_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect) { draw_rect(ctx, rect, &ctx->state.fill); }

static void stroke_disk(haikyu_canvas_context *ctx, struct haikyu_vec center, fixed radius)
{
    struct path_point path[16];
    for (unsigned i = 0; i < sizeof path / sizeof *path; ++i) {
        struct haikyu_vec unit = haikyu_angle_direction((int64_t)HAIKYU_TWO_PI * i / (sizeof path / sizeof *path));
        path[i] = (struct path_point){haikyu_vec_add(center, haikyu_vec_scale(unit, radius)), i == 0, false};
    }
    fill_path(ctx, path, sizeof path / sizeof *path, &ctx->state.stroke);
}

static void stroke_segment(haikyu_canvas_context *ctx, struct haikyu_vec a, struct haikyu_vec b,
                           struct haikyu_vec unit, fixed half_width)
{
    struct haikyu_vec offset = haikyu_vec_scale((struct haikyu_vec){-unit.y, unit.x}, half_width);
    if (ctx->state.cap == CAP_SQUARE) {
        struct haikyu_vec extension = haikyu_vec_scale(unit, half_width);
        a = difference(a, extension);
        b = haikyu_vec_add(b, extension);
    }
    struct path_point path[] = {
        {haikyu_vec_add(a, offset), true, false}, {haikyu_vec_add(b, offset), false, false},
        {difference(b, offset), false, false}, {difference(a, offset), false, false},
    };
    fill_path(ctx, path, sizeof path / sizeof *path, &ctx->state.stroke);
    if (ctx->state.cap == CAP_ROUND) {
        stroke_disk(ctx, a, half_width);
        stroke_disk(ctx, b, half_width);
    }
}

void haikyu_canvas_set_line_dash(haikyu_canvas_context *ctx, const fixed *segments, size_t count)
{
    if (count > sizeof ctx->state.dash / sizeof *ctx->state.dash)
        return;
    bool positive = false;
    for (size_t i = 0; i < count; ++i) {
        if (segments[i] < 0)
            return;
        positive |= segments[i] > 0;
    }
    if (positive)
        memcpy(ctx->state.dash, segments, count * sizeof *segments);
    ctx->state.dash_count = positive ? count : 0;
}

struct dash_state { size_t segment; fixed used; };

static void stroke_edge(haikyu_canvas_context *ctx, struct haikyu_vec a, struct haikyu_vec b,
                        fixed scale, fixed half_width, struct dash_state *dash)
{
    struct haikyu_vec delta = difference(b, a);
    fixed length = haikyu_vec_length(delta);
    if (!length)
        return;
    struct haikyu_vec unit = {haikyu_ratio(delta.x, length), haikyu_ratio(delta.y, length)};
    size_t count = ctx->state.dash_count;
    if (!count) {
        stroke_segment(ctx, a, b, unit, half_width);
        return;
    }
    size_t period = count & 1 ? count * 2 : count;
    for (fixed progress = 0; progress < length;) {
        fixed segment = haikyu_multiply(ctx->state.dash[dash->segment % count], scale);
        if (ctx->state.dash[dash->segment % count] > 0 && !segment)
            segment = 1;
        fixed remaining = segment - dash->used;
        fixed amount = remaining < length - progress ? remaining : length - progress;
        if (amount > 0 && !(dash->segment & 1))
            stroke_segment(ctx, haikyu_vec_add(a, haikyu_vec_scale(unit, progress)),
                           haikyu_vec_add(a, haikyu_vec_scale(unit, progress + amount)), unit, half_width);
        progress += amount;
        dash->used += amount;
        if (dash->used >= segment) {
            dash->segment = (dash->segment + 1) % period;
            dash->used = 0;
        }
    }
}

static void stroke_path(haikyu_canvas_context *ctx, const struct path_point *path, size_t count)
{
    struct transform transform = ctx->state.transform;
    fixed scale = haikyu_vec_length((struct haikyu_vec){transform.a, transform.b});
    fixed half_width = haikyu_multiply(ctx->state.line_width, scale) / 2;
    if (!half_width)
        return;
    size_t first = 0;
    struct dash_state dash = {0, 0};
    for (size_t i = 1; i < count; ++i) {
        if (path[i].move) {
            first = i;
            dash = (struct dash_state){0, 0};
        } else {
            stroke_edge(ctx, path[i - 1].point, path[i].point, scale, half_width, &dash);
            if (path[i].close)
                stroke_edge(ctx, path[i].point, path[first].point, scale, half_width, &dash);
        }
    }
}

void haikyu_canvas_stroke(haikyu_canvas_context *ctx) { stroke_path(ctx, ctx->path, ctx->path_count); }

void haikyu_canvas_stroke_rect(haikyu_canvas_context *ctx, struct haikyu_rect rect)
{
    struct path_point path[4];
    corners(ctx->state.transform, rect, path);
    stroke_path(ctx, path, 4);
}

static unsigned text_code(const char **text)
{
    const unsigned char *p = (const unsigned char *)*text;
    unsigned first = *p++;
    if (first < 128) {
        *text = (const char *)p;
        return first;
    }
    unsigned bytes = first >= 0xc2 && first <= 0xdf ? 2 : first >= 0xe0 && first <= 0xef ? 3 : 0;
    unsigned code = first & (bytes == 2 ? 0x1f : 0x0f);
    for (unsigned i = 1; i < bytes; ++i) {
        if ((*p & 0xc0) != 0x80) {
            *text = (const char *)p;
            return '?';
        }
        code = code * 64 + (*p++ & 0x3f);
    }
    *text = (const char *)p;
    return bytes ? code : '?';
}

static const struct canvas_glyph *glyph(unsigned code)
{
    size_t low = 0, high = sizeof canvas_font / sizeof *canvas_font;
    while (low < high) {
        size_t i = low + (high - low) / 2;
        if (canvas_font[i].code == code)
            return &canvas_font[i];
        if (canvas_font[i].code < code)
            low = i + 1;
        else
            high = i;
    }
    return &canvas_font['?' - ' '];
}

enum { GLYPH_HEIGHT = 16, GLYPH_PIXEL_LIMIT = GLYPH_HEIGHT + 1 };

struct glyph_span {
    unsigned pixel;
    fixed coverage[2];
};

static struct glyph_span glyph_span(fixed start, fixed extent)
{
    fixed leading = ONE - (start & (ONE - 1));
    if (leading > extent)
        leading = extent;
    return (struct glyph_span){.pixel = (unsigned)start >> HAIKYU_FRACTION_BITS, .coverage = {leading, extent - leading}};
}

static void draw_reduced_glyph(haikyu_canvas_context *ctx, const struct canvas_glyph *character,
                                struct haikyu_vec origin, fixed width, fixed height)
{
    /* 한 픽셀보다 작은 획도 겹친 면적만큼 합성한다. 축별로 원본 한 칸은 최대 두 픽셀에 걸친다. */
    int left = origin.x >> HAIKYU_FRACTION_BITS;
    int top = origin.y >> HAIKYU_FRACTION_BITS;
    fixed x_offset = origin.x - left * ONE;
    fixed y_offset = origin.y - top * ONE;
    fixed coverage[GLYPH_PIXEL_LIMIT][GLYPH_PIXEL_LIMIT] = {{0}};
    struct glyph_span columns[GLYPH_HEIGHT];
    for (unsigned i = 0; i < character->width; ++i)
        columns[i] = glyph_span(x_offset + i * width, width);
    for (unsigned row = 0; row < GLYPH_HEIGHT; ++row) {
        struct glyph_span y = glyph_span(y_offset + row * height, height);
        unsigned mask = 1u << (character->width - 1);
        for (unsigned i = 0; i < character->width; ++i, mask >>= 1) {
            if (!(character->rows[row] & mask))
                continue;
            struct glyph_span x = columns[i];
            for (unsigned j = 0; j < 2 && y.coverage[j]; ++j)
                for (unsigned k = 0; k < 2 && x.coverage[k]; ++k)
                    coverage[y.pixel + j][x.pixel + k] +=
                        ((int64_t)y.coverage[j] * x.coverage[k]) >> HAIKYU_FRACTION_BITS;
        }
    }
    haikyu_canvas *canvas = ctx->canvas;
    int x_count = (x_offset + character->width * width + ONE - 1) >> HAIKYU_FRACTION_BITS;
    int y_count = (y_offset + GLYPH_HEIGHT * height + ONE - 1) >> HAIKYU_FRACTION_BITS;
    int right = clipped(left + x_count, canvas->surface.size.width);
    int bottom = clipped(top + y_count, canvas->surface.size.height);
    int first_x = clipped(left, canvas->surface.size.width);
    for (int y = clipped(top, canvas->surface.size.height); y < bottom; ++y) {
        for (int x = first_x; x < right; ++x) {
            fixed area = coverage[y - top][x - left];
            if (area) {
                fixed opacity = haikyu_multiply(area, ctx->state.opacity);
                struct color color = paint_color(&ctx->state.fill, x, y);
                blend(pixel_address(canvas, x, y), canvas->on_screen, color,
                      (color.a * opacity + HALF) >> HAIKYU_FRACTION_BITS);
            }
        }
    }
}

void haikyu_canvas_fill_text(haikyu_canvas_context *ctx, const char *text, fixed x, fixed y, const fixed *max_width)
{
    fixed h = ctx->state.font_size / GLYPH_HEIGHT;
    fixed w = h;
    unsigned columns = 0;
    const char *next = text;
    while (*next)
        columns += glyph(text_code(&next))->width;
    if (!columns || !h)
        return;
    if (max_width && *max_width >= 0 && (int64_t)columns * w > *max_width)
        w = *max_width / columns;
    if (ctx->state.align == TEXT_CENTER)
        x -= w * columns / 2;
    if (ctx->state.align == TEXT_RIGHT)
        x -= w * columns;
    if (ctx->state.baseline == TEXT_MIDDLE)
        y -= h * GLYPH_HEIGHT / 2;
    else if (ctx->state.baseline != TEXT_TOP)
        y -= h * (ctx->state.baseline == TEXT_BOTTOM ? GLYPH_HEIGHT : GLYPH_HEIGHT - 3);

    struct transform transform = ctx->state.transform;
    fixed pixel_width = haikyu_multiply(w, transform.a);
    fixed pixel_height = haikyu_multiply(h, transform.d);
    bool reduced = !transform.b && !transform.c && pixel_width > 0 && pixel_height > 0 &&
                   pixel_width <= ONE && pixel_height <= ONE && (pixel_width < ONE || pixel_height < ONE);
    while (*text) {
        const struct canvas_glyph *character = glyph(text_code(&text));
        unsigned width = character->width;
        if (reduced) {
            struct haikyu_vec origin = transform_point(transform, (struct haikyu_vec){x, y});
            draw_reduced_glyph(ctx, character, origin, pixel_width, pixel_height);
            x += width * w;
            continue;
        }
        for (unsigned row = 0; row < GLYPH_HEIGHT; ++row) {
            unsigned start = 0;
            while (start < width) {
                unsigned end = start;
                while (end < width && (character->rows[row] & (1u << (width - 1 - end))))
                    ++end;
                if (end > start) {
                    haikyu_canvas_fill_rect(ctx, (struct haikyu_rect){x + start * w, y + row * h, (end - start) * w, h});
                    start = end;
                } else {
                    ++start;
                }
            }
        }
        x += width * w;
    }
}

static const haikyu_image_bitmap *bitmap_from_source(struct haikyu_image_source source)
{
    switch (source.kind) {
    case HAIKYU_IMAGE_BITMAP: return source.value.bitmap;
    case HAIKYU_IMAGE_ELEMENT: return haikyu_port_image_element(source.value.element);
    case HAIKYU_IMAGE_OFFSCREEN_CANVAS: return haikyu_port_canvas_image(source.value.offscreen_canvas);
    default: return NULL;
    }
}

static void draw_bitmap(haikyu_canvas_context *ctx, const haikyu_image_bitmap *bitmap,
                         struct haikyu_rect source, struct haikyu_rect target)
{
    struct transform inverse;
    if (source.width <= 0 || source.height <= 0 || target.width <= 0 || target.height <= 0 ||
        !invert(ctx->state.transform, &inverse))
        return;
    struct pixel_bounds bounds = clipped_rect(ctx, target);
    haikyu_canvas *canvas = ctx->canvas;
    int x0 = bounds.left, x1 = bounds.right, y0 = bounds.top, y1 = bounds.bottom;
    if (x0 >= x1 || y0 >= y1)
        return;

    fixed x_ratio = haikyu_ratio(source.width, target.width);
    fixed y_ratio = haikyu_ratio(source.height, target.height);
    fixed sx_step = haikyu_multiply(inverse.a, x_ratio);
    fixed sy_step = haikyu_multiply(inverse.b, y_ratio);
    struct haikyu_vec initial = transform_point(inverse, (struct haikyu_vec){x0 * ONE + HALF, y0 * ONE + HALF});
    unsigned opacity = ctx->state.opacity;
    unsigned channels = canvas->on_screen ? RGB : RGBA;
    fixed sx_end = source.left + source.width, sy_end = source.top + source.height;
    for (int y = y0; y < y1; ++y) {
        enum { ROWS_PER_AUDIO_POLL = 32 };
        if (canvas->on_screen && (y - y0) % ROWS_PER_AUDIO_POLL == 0)
            haikyu_port_audio_update(haikyu_performance_now());
        fixed sx = source.left + haikyu_multiply(initial.x - target.left, x_ratio);
        fixed sy = source.top + haikyu_multiply(initial.y - target.top, y_ratio);
        uint8_t *pixel = pixel_address(canvas, x0, y);
        for (int x = x0; x < x1; ++x, pixel += channels, sx += sx_step, sy += sy_step) {
            if (sx < source.left || sx >= sx_end || sy < source.top || sy >= sy_end)
                continue;
            unsigned bx = (unsigned)(sx >> HAIKYU_FRACTION_BITS);
            unsigned by = (unsigned)(sy >> HAIKYU_FRACTION_BITS);
            if (bx < bitmap->size.width && by < bitmap->size.height) {
                const uint8_t *rgba = bitmap->pixels + ((size_t)by * bitmap->size.width + bx) * RGBA;
                struct color color = {rgba[0], rgba[1], rgba[2], rgba[3]};
                blend(pixel, canvas->on_screen, color, (color.a * opacity + HALF) >> HAIKYU_FRACTION_BITS);
            }
        }
        initial.x += inverse.c;
        initial.y += inverse.d;
    }
}

void haikyu_canvas_draw_image_region(haikyu_canvas_context *ctx, struct haikyu_image_source image,
                                     struct haikyu_rect source, struct haikyu_rect target)
{
    const haikyu_image_bitmap *bitmap = bitmap_from_source(image);
    if (bitmap)
        draw_bitmap(ctx, bitmap, source, target);
}

void haikyu_canvas_draw_image_scaled(haikyu_canvas_context *ctx, struct haikyu_image_source image, struct haikyu_rect target)
{
    const haikyu_image_bitmap *bitmap = bitmap_from_source(image);
    if (bitmap)
        draw_bitmap(ctx, bitmap, (struct haikyu_rect){0, 0, bitmap->size.width * ONE, bitmap->size.height * ONE}, target);
}

void haikyu_canvas_draw_image(haikyu_canvas_context *ctx, struct haikyu_image_source image, fixed dx, fixed dy)
{
    const haikyu_image_bitmap *bitmap = bitmap_from_source(image);
    if (bitmap) {
        fixed w = bitmap->size.width * ONE, h = bitmap->size.height * ONE;
        draw_bitmap(ctx, bitmap, (struct haikyu_rect){0, 0, w, h}, (struct haikyu_rect){dx, dy, w, h});
    }
}
