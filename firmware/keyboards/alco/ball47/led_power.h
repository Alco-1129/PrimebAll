// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef struct { uint8_t r,g,b; } ball47_rgb_t;
// Sum of all 8-bit channel values. One-USB operation permits 128 units per LED.
// Applied after every animation and indicator; no LED is excluded.
static inline uint32_t ball47_limit_frame(const ball47_rgb_t *in, ball47_rgb_t *out, uint8_t count, uint32_t budget, bool enabled) {
    uint32_t sum=0;
    for (uint8_t i=0;i<count;i++) sum+=(uint32_t)in[i].r+in[i].g+in[i].b;
    uint32_t numerator = sum>budget ? budget : sum;
    for (uint8_t i=0;i<count;i++) {
        out[i].r = enabled && sum ? (uint32_t)in[i].r*numerator/sum : 0;
        out[i].g = enabled && sum ? (uint32_t)in[i].g*numerator/sum : 0;
        out[i].b = enabled && sum ? (uint32_t)in[i].b*numerator/sum : 0;
    }
    return sum;
}
