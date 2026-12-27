// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Schema 1: the existing v4.1 r2 layout, ten layers, same VIA NVM offsets.
// Legacy QMK magic is packed BCD YY/MM/DD. Do not rewrite it on boot:
// a power interruption during migration must not invalidate existing settings.
#define PRIMEBALL_VIA_MAGIC0 0x50u
#define PRIMEBALL_VIA_MAGIC1 0x42u
#define PRIMEBALL_VIA_MAGIC2 0x01u

void primeball_via_schema_1_link_check(void);

static inline bool pb_bcd(uint8_t b, unsigned *v) {
    if ((b >> 4) > 9 || (b & 15) > 9) return false;
    *v = (b >> 4) * 10u + (b & 15);
    return true;
}

static inline bool pb_via_magic_valid(uint8_t a, uint8_t b, uint8_t c) {
    if (a == PRIMEBALL_VIA_MAGIC0 && b == PRIMEBALL_VIA_MAGIC1)
        return c == PRIMEBALL_VIA_MAGIC2;
    unsigned year, month, day;
    if (!pb_bcd(a, &year) || !pb_bcd(b, &month) || !pb_bcd(c, &day)) return false;
    if (month < 1 || month > 12 || day < 1) return false;
    static const uint8_t days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    return day <= days[month - 1] + (unsigned)(month == 2 && year % 4 == 0);
}

static inline bool pb_via_range_valid(uint32_t offset, uint32_t size, uint32_t capacity, uint32_t payload) {
    return size <= payload && offset <= capacity && size <= capacity - offset;
}
