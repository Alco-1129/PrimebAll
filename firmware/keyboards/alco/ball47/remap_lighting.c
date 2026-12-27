// SPDX-License-Identifier: GPL-2.0-or-later
// Remap uses VIA RGBLight channel 2. Render with RGB Matrix, never a second engine.
#include "quantum.h"
#include "via.h"
void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (!data || !length) return;
    if (length >= 5 && data[1] == id_qmk_rgblight_channel &&
        (data[0] == id_custom_set_value || data[0] == id_custom_get_value || data[0] == id_custom_save)) {
        // Both standard channels use brightness/effect/speed/color IDs 1..4.
        if (data[0] == id_custom_save || (data[2] >= 1 && data[2] <= 4)) {
            if (data[0] == id_custom_set_value && data[2] == 2 && data[3] >= RGB_MATRIX_EFFECT_MAX) {
                data[0] = id_unhandled;
                return;
            }
            via_qmk_rgb_matrix_command(data, length);
            return;
        }
    }
    data[0] = id_unhandled;
}
