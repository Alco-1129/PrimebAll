// SPDX-License-Identifier: GPL-2.0-or-later
#include "quantum.h"
#include "rgb_matrix.h"
#include "ws2812.h"
#include "led_power.h"
static ball47_rgb_t requested[25], transmitted[25];
extern bool ball47_rgb_power_ready(void);
extern uint16_t primeball_led_channel_units(void);
static void led_init(void) { ws2812_init(); }
static void led_set_color(int index, uint8_t r, uint8_t g, uint8_t b) {
    uint8_t count=is_keyboard_left()?25:22;
    if (index>=0 && index<count) requested[index]=(ball47_rgb_t){r,g,b};
}
static void led_set_all(uint8_t r, uint8_t g, uint8_t b) {
    for (uint8_t i=0;i<(is_keyboard_left()?25:22);i++) led_set_color(i,r,g,b);
}
static void led_flush(void) {
    uint8_t count=is_keyboard_left()?25:22;
    ball47_limit_frame(requested,transmitted,count,(uint32_t)count*primeball_led_channel_units(),ball47_rgb_power_ready());
    for (uint8_t i=0;i<25;i++) {
        if (i<count) ws2812_set_color(i,transmitted[i].r,transmitted[i].g,transmitted[i].b);
        else ws2812_set_color(i,0,0,0);
    }
    ws2812_flush();
}
const rgb_matrix_driver_t rgb_matrix_driver={.init=led_init,.flush=led_flush,.set_color=led_set_color,.set_color_all=led_set_all};

void primeball_flush_power_budget(void) { led_flush(); }
