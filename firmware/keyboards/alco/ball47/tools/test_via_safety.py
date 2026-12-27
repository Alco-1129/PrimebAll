#!/usr/bin/env python3
"""Host test of PrimebAll VIA policy, guard, and patched upstream functions.

Run after applying primeball-via-schema.patch to the pinned QMK checkout:
    python tools/test_via_safety.py /path/to/qmk_firmware
Requires a native C compiler (CC, default gcc). This is not an RP2040 build.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

kb = Path(__file__).resolve().parents[1]
qmk = Path(sys.argv[1]).resolve()
via = (qmk / "quantum/via.c").read_text()

def extract(name):
    import re
    m = re.search(r'^(?:void|bool) ' + name + r'\([^\n]*\) \{', via, re.M)
    if not m:
        raise RuntimeError("Missing patched QMK function: " + name)
    start = m.start()
    depth = 1
    for i in range(m.end(), len(via)):
        depth += (via[i] == "{") - (via[i] == "}")
        if depth == 0:
            return via[start:i + 1] + "\n"
    raise RuntimeError(name)

with tempfile.TemporaryDirectory() as td:
    t = Path(td)
    (t / "quantum.h").write_text("""#pragma once
#include <stdbool.h>
#include <stdint.h>
#define DYNAMIC_KEYMAP_LAYER_COUNT 10
#define MATRIX_ROWS 8
#define MATRIX_COLS 7
#define VIA_EEPROM_LAYOUT_OPTIONS_DEFAULT 0
#define VIA_EEPROM_LAYOUT_OPTIONS_SIZE 1
#define VIA_EEPROM_CUSTOM_CONFIG_SIZE 0
#define VIA_PROTOCOL_VERSION 13
#define VIA_FIRMWARE_VERSION 0
#define QMK_KEYCODES_VERSION_BCD 0
typedef uint8_t matrix_row_t;
""")
    # Extract actual enum values, rather than maintaining duplicate protocol IDs.
    import re
    header = (qmk / "quantum/via.h").read_text()
    enums = [re.search(r'enum ' + name + r' \{.*?\};', header, re.S).group()
             for name in ("via_command_id", "via_keyboard_value_id", "via_channel_id")]
    (t / "via.h").write_text("#pragma once\n#include \"quantum.h\"\n" + "\n".join(enums) + "\n")
    (t / "raw_hid.h").write_text("#include <stdint.h>\nvoid raw_hid_send(uint8_t *, uint8_t);\n")
    (t / "dynamic_keymap.h").write_text("#include <stdint.h>\nuint16_t dynamic_keymap_macro_get_buffer_size(void);\n")
    functions = "\n".join(extract(n) for n in ("primeball_via_schema_1_link_check",
        "via_eeprom_is_valid", "via_eeprom_set_valid", "eeconfig_init_via", "via_init", "raw_hid_receive"))
    (t / "core.c").write_text(r'''
#include "quantum.h"
#include "via.h"
#include "primeball_via_policy.h"
#include "raw_hid.h"
#include "dynamic_keymap.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static uint8_t magic[3], report[32];
static unsigned sends, changes, erases, resets, macro_resets, reads;
void nvm_via_read_magic(uint8_t *a,uint8_t *b,uint8_t *c){*a=magic[0];*b=magic[1];*c=magic[2];}
void nvm_via_update_magic(uint8_t a,uint8_t b,uint8_t c){magic[0]=a;magic[1]=b;magic[2]=c;changes++;}
void nvm_via_erase(void){erases++;}
void via_set_layout_options(uint32_t v){(void)v;}
uint32_t via_get_layout_options(void){return 0;}
void via_set_layout_options_kb(uint32_t v){(void)v;}
void dynamic_keymap_reset(void){resets++;}
void dynamic_keymap_macro_reset(void){macro_resets++;}
void raw_hid_send(uint8_t *d,uint8_t n){assert(n==32);memcpy(report,d,n);sends++;}
uint16_t dynamic_keymap_macro_get_buffer_size(void){return 101;}
uint8_t dynamic_keymap_macro_get_count(void){return 16;}
uint8_t dynamic_keymap_get_layer_count(void){return 10;}
uint32_t timer_read32(void){return 0;}
matrix_row_t matrix_get_row(uint8_t r){return 1u << (r%7);}
void via_set_device_indication(uint8_t v){(void)v;}
void via_custom_value_command(uint8_t *d,uint8_t n){(void)d;(void)n;}
uint16_t dynamic_keymap_get_keycode(uint8_t l,uint8_t r,uint8_t c){(void)l;(void)r;(void)c;reads++;return 0x1234;}
void dynamic_keymap_set_keycode(uint8_t l,uint8_t r,uint8_t c,uint16_t k){(void)l;(void)r;(void)c;(void)k;changes++;}
void dynamic_keymap_get_buffer(uint16_t o,uint16_t n,uint8_t *d){assert(o+n<=1120 && n<=28);memset(d,0x5a,n);reads++;}
void dynamic_keymap_set_buffer(uint16_t o,uint16_t n,uint8_t *d){assert(o+n<=1120 && n<=28);(void)d;changes++;}
void dynamic_keymap_macro_get_buffer(uint16_t o,uint16_t n,uint8_t *d){assert(o+n<=101 && n<=28);memset(d,0x5b,n);reads++;}
void dynamic_keymap_macro_set_buffer(uint16_t o,uint16_t n,uint8_t *d){assert(o+n<=101 && n<=28);(void)d;changes++;}
void via_init_kb(void);
bool via_command_kb(uint8_t *,uint8_t);
''' + functions + r'''
int main(void) {
    // A new build must preserve valid old data without changing its marker.
    magic[0]=0x26;magic[1]=0x12;magic[2]=0x15;
    via_init();
    assert(erases==0 && resets==0 && macro_resets==0 && changes==0);
    assert(magic[0]==0x26 && magic[1]==0x12 && magic[2]==0x15);
    // New schema marker is stable and unrecognized schema IDs are invalid.
    via_eeprom_set_valid(true);
    assert(magic[0]==0x50 && magic[1]==0x42 && magic[2]==0x01);
    via_init(); assert(resets==0 && macro_resets==0);
    assert(!pb_via_magic_valid(0x50,0x42,0x02));
    assert(!pb_via_magic_valid(0xff,0xff,0xff));
    assert(!pb_via_magic_valid(0x26,0x02,0x29));
    assert(pb_via_magic_valid(0x24,0x02,0x29));
    assert(!pb_via_magic_valid(0x26,0x04,0x31));
    assert(!pb_via_magic_valid(0x2a,0x01,0x01));
    via_eeprom_set_valid(false); via_init();
    assert(erases==1 && resets==1 && macro_resets==1 && via_eeprom_is_valid());
    // Check all range values at, before, and after report and NVM boundaries.
    const uint8_t commands[]={id_dynamic_keymap_get_buffer,id_dynamic_keymap_set_buffer,
       id_dynamic_keymap_macro_get_buffer,id_dynamic_keymap_macro_set_buffer};
    unsigned cases=0;
    for(unsigned k=0;k<4;k++){
        unsigned cap=k<2?1120:101;
        unsigned offsets[]={0,1,cap-28,cap-1,cap,cap+1,65535};
        for(unsigned j=0;j<sizeof offsets/sizeof offsets[0];j++){
            for(unsigned n=0;n<256;n++){
                unsigned o=offsets[j];
                uint8_t d[32]={commands[k],o>>8,o,n};
                unsigned before_reads=reads,before_changes=changes,before_sends=sends;
                bool valid=n<=28 && o<=cap && n<=cap-o;
                raw_hid_receive(d,32);
                assert(sends==before_sends+1);
                assert((report[0]!=id_unhandled)==valid);
                assert((reads!=before_reads || changes!=before_changes)==valid);
                cases++;
            }
        }
    }
    uint8_t bad[32]={id_dynamic_keymap_set_keycode,10,0,0,0,0};
    raw_hid_receive(bad,32);assert(report[0]==id_unhandled);
    uint8_t good[32]={id_dynamic_keymap_set_keycode,9,7,6,0,0};
    raw_hid_receive(good,32);assert(report[0]==id_dynamic_keymap_set_keycode);
    uint8_t row_bad[32]={id_dynamic_keymap_get_keycode,0,8,0};
    raw_hid_receive(row_bad,32);assert(report[0]==id_unhandled);
    uint8_t col_bad[32]={id_dynamic_keymap_get_keycode,0,0,7};
    raw_hid_receive(col_bad,32);assert(report[0]==id_unhandled);
    unsigned old_sends=sends;
    for(unsigned n=0;n<32;n++)assert(via_command_kb(good,n));
    assert(via_command_kb(NULL,32));assert(sends==old_sends);
    uint8_t matrix[32]={id_get_keyboard_value,id_switch_matrix_state,0};
    raw_hid_receive(matrix,32);
    for(unsigned r=0;r<8;r++)assert(report[3+r]==(1u<<(r%7)));
    printf("PASS: %u bulk boundary cases; key coordinates, short reports, EEPROM migration/reset, Remap matrix readout\n",cases);
    return 0;
}
''')
    cmd = [os.environ.get("CC", "gcc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
           "-DPRIMEBALL_VIA_SCHEMA=1", "-DVIA_INSECURE", "-I"+str(t), "-I"+str(kb),
           str(t/"core.c"), str(kb/"primeball_via_guard.c"), "-o", str(t/"test")]
    subprocess.run(cmd, check=True)
    subprocess.run([str(t/"test")], check=True)
