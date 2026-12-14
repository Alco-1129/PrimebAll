// SPDX-License-Identifier: GPL-2.0-or-later
#include "quantum.h"
#include "split_util.h"
#include "usb_main.h"

void __real_protocol_pre_task(void);
// A peripheral must keep scanning and serving the split link even when its
// own (unused for HID) USB host sleeps. The central retains upstream remote
// wake handling. Power/OLED/RGB gates still follow local USB configuration.
void __wrap_protocol_pre_task(void) {
    if (is_keyboard_master()) {
        __real_protocol_pre_task();
    } else {
        usb_event_queue_task();
    }
}
