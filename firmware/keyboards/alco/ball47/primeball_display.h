// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>
#define PRIMEBALL_KEY_SLOTS 56
#define PRIMEBALL_DISPLAY_BYTES 512
typedef struct {
    uint16_t codes[PRIMEBALL_KEY_SLOTS];
    uint8_t layer;
    bool usb_left, auto_enabled, auto_active, link, sensor_ready;
    int16_t dx, dy;
    uint16_t cpi;
    bool scroll_active;
    uint8_t scroll_axis, scroll_divisor;
} primeball_display_t;
void primeball_render(uint8_t frame[PRIMEBALL_DISPLAY_BYTES], bool left, const primeball_display_t *data, uint32_t now, const char *(*label)(uint16_t));
