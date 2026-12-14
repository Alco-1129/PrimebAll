// SPDX-License-Identifier: GPL-2.0-or-later
#include "matrix.h"
#include "gpio.h"
#include "spi_master.h"
#include "timer.h"
#include "wait.h"

// MCP23S17 bank0: A0..A6 columns, B0..B3 rows. Only one row drives low;
// other rows float. A7 drives high as a stuck-low bus sanity check.
enum { IODIRA=0x00, IODIRB=0x01, IPOLA=0x02, IPOLB=0x03,
       IOCON=0x0a, GPPUA=0x0c, GPIOA=0x12, OLATA=0x14, OLATB=0x15 };
static bool ready;
static uint32_t last_scan, retry_at;

static bool transfer(uint8_t reg, uint8_t *value, bool read) {
    if (!spi_start(PrimebAll_MATRIX_CS, false, 0, 64)) return false;
    bool ok=spi_write(read?0x41:0x40)==SPI_STATUS_SUCCESS && spi_write(reg)==SPI_STATUS_SUCCESS;
    if (ok) {
        if (read) { spi_status_t v=spi_read();ok=v>=0;if(ok)*value=(uint8_t)v; }
        else ok=spi_write(*value)==SPI_STATUS_SUCCESS;
    }
    spi_stop();return ok;
}
static bool put(uint8_t reg,uint8_t value) { return transfer(reg,&value,false); }
static bool get(uint8_t reg,uint8_t *value) { return transfer(reg,value,true); }
static bool initialize(void) {
    uint8_t check;
    // 0x05 is IOCON in bank1 and GPINTENB in bank0: either way this forces
    // bank0 safely after a processor-only reset, without selecting PMW3360.
    return put(0x05,0) && put(IOCON,0x08) && put(IPOLA,0) && put(IPOLB,0) &&
        put(OLATB,0) && put(OLATA,0x80) && put(IODIRA,0x7f) &&
        put(GPPUA,0x7f) && put(IODIRB,0x0f) &&
        get(IOCON,&check) && check==0x08 && get(IODIRA,&check) && check==0x7f;
}
void matrix_init_custom(void) {
    gpio_write_pin_high(PrimebAll_MATRIX_CS);gpio_set_pin_output(PrimebAll_MATRIX_CS);
    gpio_write_pin_high(PMW33XX_CS_PIN);gpio_set_pin_output(PMW33XX_CS_PIN);
    spi_init();ready=initialize();last_scan=timer_read32();retry_at=last_scan;
}
bool matrix_scan_custom(matrix_row_t current_matrix[]) {
    uint32_t now=timer_read32();
    if ((uint32_t)(now-last_scan)<1) return false;
    last_scan=now;
    matrix_row_t next[4]={0};
    bool attempted=ready;
    if (!ready && (int32_t)(now-retry_at)>=0) { attempted=true;ready=initialize(); }
    if (ready) {
        uint8_t check;
        ready=get(IOCON,&check) && check==0x08;
        for (uint8_t row=0;ready && row<4;row++) {
            uint8_t columns=0;
            ready=put(IODIRB,(uint8_t)(0x0f & ~(1u<<row)));
            if(ready) { wait_us(30);ready=get(GPIOA,&columns) && (columns&0x80); }
            if(ready)next[row]=(matrix_row_t)(~columns & 0x7f);
        }
        bool released=put(IODIRB,0x0f);ready=ready && released;
    }
    if (!ready) {
        // Release every local key on a bus failure; never publish a partial scan.
        for(uint8_t row=0;row<4;row++)next[row]=0;
        if(attempted)retry_at=now+20;
    }
    bool changed=false;
    for (uint8_t row=0;row<4;row++) {
        changed|=next[row]!=current_matrix[row];current_matrix[row]=next[row];
    }
    return changed;
}
