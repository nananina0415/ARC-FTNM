#ifndef HAIKYU_PHYSICS_H
#define HAIKYU_PHYSICS_H

#include "browser_api.h"

/* 물리 원점은 코트 왼쪽 바닥이며 Y축은 위를 향한다. 거리 단위는 논리 픽셀, 속도 단위는 픽셀/틱이다. */
struct haikyu_vec { haikyu_number x, y; };
enum { HAIKYU_PI = 205887, HAIKYU_HALF_PI = 102944, HAIKYU_TWO_PI = 411775 };
enum haikyu_shape { HAIKYU_CIRCLE, HAIKYU_CAPSULE };

struct haikyu_body {
    enum haikyu_shape shape;
    struct haikyu_vec center;
    haikyu_number radius;
    haikyu_number length;
    haikyu_number angle;
    bool is_arm;
};

struct haikyu_court { haikyu_number width, height; };

enum haikyu_boundary { HAIKYU_BOTTOM, HAIKYU_TOP, HAIKYU_LEFT, HAIKYU_RIGHT, HAIKYU_BOUNDARY_COUNT };
struct haikyu_hit {
    struct haikyu_vec normal;
    haikyu_number depth;
};
struct haikyu_boundary_hit {
    enum haikyu_boundary side;
    struct haikyu_hit contact;
};

haikyu_number haikyu_multiply(haikyu_number a, haikyu_number b);
haikyu_number haikyu_ratio(int64_t numerator, int64_t denominator);
struct haikyu_vec haikyu_vec_add(struct haikyu_vec a, struct haikyu_vec b);
struct haikyu_vec haikyu_vec_scale(struct haikyu_vec vector, haikyu_number scale);
haikyu_number haikyu_vec_length(struct haikyu_vec vector);
struct haikyu_vec haikyu_angle_direction(haikyu_number radians);
bool haikyu_point_in_circle(struct haikyu_vec point, struct haikyu_vec center, haikyu_number radius);
struct haikyu_body haikyu_resolve_body(struct haikyu_vec position, struct haikyu_body body);
struct haikyu_vec haikyu_capsule_half_axis(const struct haikyu_body *body);
bool haikyu_capsule_is_vertical(const struct haikyu_body *body);

/* 두 바디의 접촉 법선은 a에서 b를 향한다. 두 캡슐끼리는 검사하지 않는다. */
bool haikyu_detect_bodies(const struct haikyu_body *a, const struct haikyu_body *b, struct haikyu_hit *hit);
size_t haikyu_detect_boundaries(const struct haikyu_body *body, struct haikyu_court court,
                                struct haikyu_boundary_hit hits[HAIKYU_BOUNDARY_COUNT]);

/* normal은 a가 밀려나는 방향이다. 정지한 경계는 b의 속도와 반발계수를 0으로 전달한다. */
void haikyu_resolve_collision(struct haikyu_vec *a, haikyu_number restitution_a,
                              struct haikyu_vec *b, haikyu_number restitution_b, struct haikyu_vec normal);

#endif
