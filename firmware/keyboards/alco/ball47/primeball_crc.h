// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <stddef.h>
static inline uint16_t pb_crc16(const uint8_t *data,size_t n) {
    uint16_t crc=0xffff;
    while(n--) {
        crc^=(uint16_t)*data++<<8;
        for(unsigned b=0;b<8;b++)crc=crc&0x8000?(uint16_t)((crc<<1)^0x1021):(uint16_t)(crc<<1);
    }
    return crc;
}
