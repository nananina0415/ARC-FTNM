#include "physics.h"

haikyu_number haikyu_multiply(haikyu_number a, haikyu_number b)
{
    return (int64_t)a * b / HAIKYU_NUMBER_ONE;
}

haikyu_number haikyu_ratio(int64_t numerator, int64_t denominator)
{
    return numerator * HAIKYU_NUMBER_ONE / denominator;
}

struct haikyu_vec haikyu_vec_add(struct haikyu_vec a, struct haikyu_vec b)
{
    return (struct haikyu_vec){a.x + b.x, a.y + b.y};
}

static struct haikyu_vec subtract(struct haikyu_vec a, struct haikyu_vec b)
{
    return (struct haikyu_vec){a.x - b.x, a.y - b.y};
}

struct haikyu_vec haikyu_vec_scale(struct haikyu_vec vector, haikyu_number scale)
{
    return (struct haikyu_vec){haikyu_multiply(vector.x, scale), haikyu_multiply(vector.y, scale)};
}

static int64_t dot(struct haikyu_vec a, struct haikyu_vec b)
{
    return (int64_t)a.x * b.x + (int64_t)a.y * b.y;
}

bool haikyu_point_in_circle(struct haikyu_vec point, struct haikyu_vec center, haikyu_number radius)
{
    struct haikyu_vec delta = subtract(point, center);
    return radius >= 0 && dot(delta, delta) <= (int64_t)radius * radius;
}

static uint64_t integer_sqrt(uint64_t value)
{
    uint64_t root = 0;
    uint64_t bit = UINT64_C(1) << 62;
    while (bit > value)
        bit >>= 2;
    while (bit) {
        if (value >= root + bit) {
            value -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

haikyu_number haikyu_vec_length(struct haikyu_vec vector)
{
    return integer_sqrt(dot(vector, vector));
}

static haikyu_number sine(haikyu_number angle)
{
    angle %= HAIKYU_TWO_PI;
    if (angle > HAIKYU_PI)
        angle -= HAIKYU_TWO_PI;
    if (angle < -HAIKYU_PI)
        angle += HAIKYU_TWO_PI;
    if (angle == HAIKYU_HALF_PI || angle == -HAIKYU_HALF_PI)
        return angle > 0 ? HAIKYU_NUMBER_ONE : -HAIKYU_NUMBER_ONE;
    if (angle > HAIKYU_HALF_PI)
        angle = HAIKYU_PI - angle;
    if (angle < -HAIKYU_HALF_PI)
        angle = -HAIKYU_PI - angle;
    /* ±π/2 구간의 다항식으로 캡슐 방향을 구한다. */
    haikyu_number square = haikyu_multiply(angle, angle);
    haikyu_number polynomial = HAIKYU_NUMBER_ONE / 120 - square / 5040;
    polynomial = HAIKYU_NUMBER_ONE / 6 - haikyu_multiply(square, polynomial);
    return haikyu_multiply(angle, HAIKYU_NUMBER_ONE - haikyu_multiply(square, polynomial));
}

static haikyu_number cosine(haikyu_number angle)
{
    return sine(HAIKYU_HALF_PI - angle % HAIKYU_TWO_PI);
}

struct haikyu_vec haikyu_angle_direction(haikyu_number radians)
{
    return (struct haikyu_vec){cosine(radians), sine(radians)};
}

struct haikyu_body haikyu_resolve_body(struct haikyu_vec position, struct haikyu_body body)
{
    body.center = haikyu_vec_add(position, body.center);
    return body;
}

struct haikyu_vec haikyu_capsule_half_axis(const struct haikyu_body *body)
{
    if (body->shape != HAIKYU_CAPSULE)
        return (struct haikyu_vec){0};
    return haikyu_vec_scale(haikyu_angle_direction(body->angle), body->length / 2);
}

bool haikyu_capsule_is_vertical(const struct haikyu_body *body)
{
    if (body->shape != HAIKYU_CAPSULE)
        return false;
    haikyu_number horizontal = cosine(body->angle);
    return horizontal >= -HAIKYU_NUMBER_ONE / 10 && horizontal <= HAIKYU_NUMBER_ONE / 10;
}

static struct haikyu_vec closest_on_capsule(struct haikyu_vec point, const struct haikyu_body *capsule)
{
    struct haikyu_vec axis = haikyu_capsule_half_axis(capsule);
    struct haikyu_vec start = subtract(capsule->center, axis);
    struct haikyu_vec segment = haikyu_vec_add(axis, axis);
    int64_t projection = dot(subtract(point, start), segment);
    int64_t length_squared = dot(segment, segment);
    if (projection <= 0)
        return start;
    if (projection >= length_squared)
        return haikyu_vec_add(capsule->center, axis);
    /* 비율은 0~1 범위다. 곱셈 전에 두 항을 함께 줄여 64비트 중간값을 유지한다. */
    while (projection > INT64_MAX / HAIKYU_NUMBER_ONE) {
        projection /= 2;
        length_squared /= 2;
    }
    return haikyu_vec_add(start, haikyu_vec_scale(segment, haikyu_ratio(projection, length_squared)));
}

bool haikyu_detect_bodies(const struct haikyu_body *a, const struct haikyu_body *b, struct haikyu_hit *hit)
{
    if (a->shape == HAIKYU_CAPSULE && b->shape == HAIKYU_CAPSULE)
        return false;
    struct haikyu_vec a_center = a->center;
    struct haikyu_vec b_center = b->center;
    if (a->shape == HAIKYU_CAPSULE)
        a_center = closest_on_capsule(b_center, a);
    if (b->shape == HAIKYU_CAPSULE)
        b_center = closest_on_capsule(a_center, b);

    struct haikyu_vec delta = subtract(b_center, a_center);
    int64_t distance_squared = dot(delta, delta);
    haikyu_number radius = a->radius + b->radius;
    if (!distance_squared || distance_squared >= (int64_t)radius * radius)
        return false;

    haikyu_number distance = integer_sqrt(distance_squared);
    *hit = (struct haikyu_hit){{haikyu_ratio(delta.x, distance), haikyu_ratio(delta.y, distance)},
                               radius - distance};
    return true;
}

size_t haikyu_detect_boundaries(const struct haikyu_body *body, struct haikyu_court court,
                                struct haikyu_boundary_hit hits[HAIKYU_BOUNDARY_COUNT])
{
    struct haikyu_vec axis = haikyu_capsule_half_axis(body);
    haikyu_number half_width = body->radius + (axis.x < 0 ? -axis.x : axis.x);
    haikyu_number half_height = body->radius + (axis.y < 0 ? -axis.y : axis.y);
    size_t count = 0;
    const haikyu_number one = HAIKYU_NUMBER_ONE;
    const struct haikyu_boundary_hit edges[] = {
        {HAIKYU_BOTTOM, {{0, one}, half_height - body->center.y}},
        {HAIKYU_TOP, {{0, -one}, body->center.y + half_height - court.height}},
        {HAIKYU_LEFT, {{one, 0}, half_width - body->center.x}},
        {HAIKYU_RIGHT, {{-one, 0}, body->center.x + half_width - court.width}},
    };
    for (size_t i = 0; i < HAIKYU_BOUNDARY_COUNT; ++i)
        if (edges[i].contact.depth > 0)
            hits[count++] = edges[i];
    return count;
}

void haikyu_resolve_collision(struct haikyu_vec *a, haikyu_number restitution_a,
                              struct haikyu_vec *b, haikyu_number restitution_b, struct haikyu_vec normal)
{
    haikyu_number relative_speed = dot(subtract(*a, *b), normal) / HAIKYU_NUMBER_ONE;
    if (relative_speed >= 0)
        return;
    if (restitution_a > 0 && restitution_b > 0) {
        haikyu_number restitution = restitution_a < restitution_b ? restitution_a : restitution_b;
        haikyu_number impulse = -haikyu_multiply(HAIKYU_NUMBER_ONE + restitution, relative_speed) / 2;
        struct haikyu_vec change = haikyu_vec_scale(normal, impulse);
        *a = haikyu_vec_add(*a, change);
        *b = subtract(*b, change);
    } else if (restitution_a > 0) {
        haikyu_number impulse = -haikyu_multiply(HAIKYU_NUMBER_ONE + restitution_a, relative_speed);
        *a = haikyu_vec_add(*a, haikyu_vec_scale(normal, impulse));
    } else if (restitution_b > 0) {
        haikyu_number impulse = haikyu_multiply(HAIKYU_NUMBER_ONE + restitution_b, relative_speed);
        *b = haikyu_vec_add(*b, haikyu_vec_scale(normal, impulse));
    } else {
        haikyu_number speed_a = dot(*a, normal) / HAIKYU_NUMBER_ONE;
        haikyu_number speed_b = dot(*b, normal) / HAIKYU_NUMBER_ONE;
        *a = subtract(*a, haikyu_vec_scale(normal, speed_a));
        *b = subtract(*b, haikyu_vec_scale(normal, speed_b));
    }
}
