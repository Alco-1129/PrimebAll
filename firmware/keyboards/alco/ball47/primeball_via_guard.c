// SPDX-License-Identifier: GPL-2.0-or-later
#include "quantum.h"
#include "via.h"
#include "raw_hid.h"
#include "dynamic_keymap.h"
#include "primeball_via_policy.h"
#include <string.h>
// Pinned QMK raw_hid.h documents fixed 32-byte reports.
#define PRIMEBALL_VIA_REPORT_SIZE 32u
#ifdef RAW_EPSIZE
_Static_assert(RAW_EPSIZE == PRIMEBALL_VIA_REPORT_SIZE, "Unexpected Raw HID report size");
#endif

// Defined by the pinned-QMK patch. A missing patch must fail at link time
// rather than silently reverting to destructive build-date validation.
_Static_assert(DYNAMIC_KEYMAP_LAYER_COUNT == 10 && MATRIX_ROWS == 8 && MATRIX_COLS == 7,
               "EEPROM schema changed: implement an explicit migration");
_Static_assert(VIA_EEPROM_LAYOUT_OPTIONS_SIZE == 1 && VIA_EEPROM_CUSTOM_CONFIG_SIZE == 0,
               "VIA EEPROM layout changed: implement an explicit migration");
void via_init_kb(void) {
    primeball_via_schema_1_link_check();
}

static bool reject(uint8_t *data, uint8_t length) {
    if (length == PRIMEBALL_VIA_REPORT_SIZE) {
        memset(data, 0, length);
        data[0] = id_unhandled;
        raw_hid_send(data, length);
    }
    return true;
}

bool via_command_kb(uint8_t *data, uint8_t length) {
    if (!data || length != PRIMEBALL_VIA_REPORT_SIZE || length < 6) return true;

    switch (data[0]) {
        case id_dynamic_keymap_get_keycode:
        case id_dynamic_keymap_set_keycode:
            if (data[1] >= DYNAMIC_KEYMAP_LAYER_COUNT ||
                data[2] >= MATRIX_ROWS || data[3] >= MATRIX_COLS)
                return reject(data, length);
            break;

        case id_dynamic_keymap_get_buffer:
        case id_dynamic_keymap_set_buffer:
        case id_dynamic_keymap_macro_get_buffer:
        case id_dynamic_keymap_macro_set_buffer: {
            const uint32_t offset = ((uint32_t)data[1] << 8) | data[2];
            const uint32_t size = data[3];
            const bool macro = data[0] == id_dynamic_keymap_macro_get_buffer ||
                               data[0] == id_dynamic_keymap_macro_set_buffer;
            const uint32_t capacity = macro ? dynamic_keymap_macro_get_buffer_size() :
                (uint32_t)DYNAMIC_KEYMAP_LAYER_COUNT * MATRIX_ROWS * MATRIX_COLS * 2;
            if (!pb_via_range_valid(offset, size, capacity, length - 4u))
                return reject(data, length);
            break;
        }
        default: break;
    }
    // Upstream VIA handles all valid requests and sends their normal reply.
    return false;
}
