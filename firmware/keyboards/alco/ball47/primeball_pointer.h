// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>
#define PRIMEBALL_POINTER_KEYS 56
#define PRIMEBALL_AXIS_THRESHOLD 12
#define PRIMEBALL_AXIS_IDLE_MS 180
enum { PRIMEBALL_AXIS_WAIT, PRIMEBALL_AXIS_VERTICAL, PRIMEBALL_AXIS_HORIZONTAL };
typedef struct {
    uint16_t cpi;
    uint8_t divisor, axis;
    bool auto_enabled, held[PRIMEBALL_POINTER_KEYS];
    int32_t pending_x, pending_y, remainder;
    uint32_t last_motion;
} primeball_pointer_t;
void primeball_pointer_load(primeball_pointer_t *p, uint32_t saved);
uint32_t primeball_pointer_save(const primeball_pointer_t *p);
bool primeball_pointer_active(const primeball_pointer_t *p);
bool primeball_pointer_hold(primeball_pointer_t *p, uint8_t slot, bool pressed, bool scroll_key);
void primeball_pointer_release_all(primeball_pointer_t *p);
void primeball_pointer_cpi(primeball_pointer_t *p, bool increase);
void primeball_pointer_speed(primeball_pointer_t *p, bool increase);
void primeball_pointer_motion(primeball_pointer_t *p, int16_t x, int16_t y, uint32_t now, int8_t *h, int8_t *v);
