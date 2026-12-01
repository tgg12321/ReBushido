#ifndef GL_MATH_H
#define GL_MATH_H
/* The few numbers the remastered picture's files work out on the
 * processor with no C library (nothing of the window's links libm): a
 * square root, a floor and a sine, each once. They are the very steps
 * the files had each of their own, so every picture is the same. */
#include "common.h"

#define GL_MATH_PI 3.14159265f
/* Newton's steps at most for a root; it stops sooner once it holds */
#define GL_MATH_ROOT_STEPS 64
/* the sine's series: its terms after the first */
#define GL_MATH_SINE_TERMS 10

/* The square root of `value`, 0 for none above 0. */
static inline float port_GlRoot(float value) {
    float root;
    float last = 0.0f;
    s32 i;

    if (value <= 0.0f) {
        return 0.0f;
    }
    root = value > 1.0f ? value : 1.0f;
    for (i = 0; i < GL_MATH_ROOT_STEPS && root != last; i++) {
        last = root;
        root = 0.5f * (root + value / root);
    }
    return root;
}

/* The whole number at or below `value`. */
static inline float port_GlFloor(float value) {
    float whole = (float)(s32)value;

    return whole > value ? whole - 1.0f : whole;
}

/* The sine of `angle` radians, by its series once `angle` is brought within
 * half a turn. */
static inline float port_GlSin(float angle) {
    float term;
    float sum;
    s32 i;

    while (angle > GL_MATH_PI) {
        angle -= 2.0f * GL_MATH_PI;
    }
    while (angle < -GL_MATH_PI) {
        angle += 2.0f * GL_MATH_PI;
    }
    term = angle;
    sum = angle;
    for (i = 1; i < GL_MATH_SINE_TERMS; i++) {
        term *= -angle * angle / (float)((2 * i) * (2 * i + 1));
        sum += term;
    }
    return sum;
}

#endif /* GL_MATH_H */
