// SPDX-License-Identifier: GPL-2.0-or-later
#include "ball47.h"
#include "transactions.h"
#include "usb_device_state.h"
#include "usb_util.h"
#include "drivers/sensors/pmw33xx_common.h"
#include "bootloader.h"
#include "wait.h"
extern void primeball_flush_power_budget(void);
extern void primeball_rs485_priority_break(void);
extern bool primeball_rs485_right_priority_seen(void);
extern void primeball_rs485_resume_rx_if_idle(void);
#include <stdio.h>
#include <string.h>
#include "eeconfig.h"
#include "split_util.h"
#include "primeball_display.h"
#include "primeball_pointer.h"
#include "pointing_device_auto_mouse.h"

static bool power_allowed, sensor_ready, power_fault;
static volatile bool remote_allowed;
static volatile uint32_t last_power_rx;
static uint32_t fault_until;
enum { PB_POWER_SINGLE = 0 };
static bool local_configured(void) {
    return usb_device_state_get_configure_state()==USB_DEVICE_STATE_CONFIGURED;
}
typedef struct __attribute__((packed)) { uint8_t allow,mode; } power_command_t;
typedef struct __attribute__((packed)) { uint8_t configured,port_off,fault; } power_reply_t;
uint16_t primeball_led_channel_units(void) {
    if (!power_allowed || power_fault) return 0;
    if (is_keyboard_master()) return local_configured()?128:0;
    return remote_allowed && timer_elapsed32(last_power_rx)<=100?128:0;
}
static uint32_t last_power_sync, last_sensor_init;
static uint16_t cpi = 1600;
static primeball_pointer_t pointer={.cpi=1600,.divisor=16,.auto_enabled=true};
static bool settings_dirty;
static bool transport_was_connected;
static uint32_t settings_changed;
static void settings_change(void) { settings_dirty=true;settings_changed=timer_read32(); }
static void settings_flush(void) {
    if(settings_dirty&&is_keyboard_master()){eeconfig_update_kb(primeball_pointer_save(&pointer));settings_dirty=false;}
}


// Both processors retain their own Remap EEPROM. The USB central reads only
// its local 10-layer map; keymap EEPROM is deliberately never mirrored over TRRS.
typedef struct __attribute__((packed)) {
    uint16_t codes[PRIMEBALL_KEY_SLOTS];
    uint8_t layer, usb_left, auto_enabled, auto_active, scroll_active, scroll_axis, scroll_divisor;
    uint16_t cpi;
} ui_packet_t;
_Static_assert(sizeof(ui_packet_t) <= RPC_M2S_BUFFER_SIZE, "UI RPC buffer too small");
static uint16_t held_codes[PRIMEBALL_KEY_SLOTS];
static ui_packet_t incoming_ui, previous_ui;
static bool ui_received;
static uint32_t last_ui_rx, last_ui_tx, last_ui_attempt, last_oled, last_motion_frame;
static int32_t motion_x, motion_y;
static int16_t display_dx, display_dy;
static void ui_sync(uint8_t n,const void *in,uint8_t out_n,void *out) {
    (void)out_n;(void)out;
    if(n!=sizeof(ui_packet_t))return;
    memcpy(&incoming_ui,in,sizeof(incoming_ui));
    last_ui_rx=timer_read32();ui_received=true;
}
static ui_packet_t central_ui(void) {
    ui_packet_t p={0};memcpy(p.codes,held_codes,sizeof(held_codes));
    p.layer=get_highest_layer(layer_state|default_layer_state);
    p.usb_left=is_keyboard_left();p.auto_enabled=get_auto_mouse_enable();
    p.auto_active=layer_state_is(9);p.scroll_active=primeball_pointer_active(&pointer);
    p.scroll_axis=pointer.axis;p.scroll_divisor=pointer.divisor;p.cpi=pointer.cpi;return p;
}
static void update_ui_link(void) {
    if(!is_keyboard_master())return;
    ui_packet_t p=central_ui();
    if(timer_elapsed32(last_ui_attempt)>=50 &&
       (memcmp(&p,&previous_ui,sizeof(p)) || timer_elapsed32(last_ui_tx)>=250)) {
        last_ui_attempt=timer_read32();
        if(transaction_rpc_send(PrimebAll_UI_SYNC,sizeof(p),&p)) {
            previous_ui=p;last_ui_tx=timer_read32();
        }
    }
}
static const char *display_key_label(uint16_t code) {
    switch(code){
        case PrimebAll_AUTO_MOUSE:return "AM";
        case PrimebAll_CPI_UP:return "CPI+";
        case PrimebAll_CPI_DOWN:return "CPI-";
        case PrimebAll_SCROLL:return "SC HOLD";
        case PrimebAll_SCROLL_DOWN:return "SCR-";
        case PrimebAll_SCROLL_UP:return "SCR+";
        default:break;
    }
    const char *p=get_keycode_string(code);
    static char compact[32];unsigned n=0;
    while(*p&&n<sizeof(compact)-1){
        if(p[0]=='K'&&p[1]=='C'&&p[2]=='_'){p+=3;continue;}
        compact[n++]=*p++;
    }
    compact[n]=0;return compact;
}
layer_state_t layer_state_set_kb(layer_state_t state) {
    return layer_state_set_user(state)&0x3ffu;
}
layer_state_t default_layer_state_set_kb(layer_state_t state) {
    state=default_layer_state_set_user(state)&0x3ffu;
    return state?state:1;
}

// QMK SPLIT_USB_DETECT elects the USB-configured side. Module 5V is also
// powered from TRRS, so it cannot be used as a USB-presence detector.
// Use exactly one external USB cable; the hardware does not support dual USB.
static void power_off(void) {
    gpio_write_pin_low(PrimebAll_RGB_OE_ENABLE);
    gpio_write_pin_low(WS2812_DI_PIN);
    gpio_write_pin_low(PrimebAll_RGB_EN);
    if (!is_keyboard_left()) {
        gpio_write_pin_low(PrimebAll_SENSOR_RESET);
        // Keep the shared matrix SPI pins active. U12 has Ioff isolation,
        // and U18 releases sensor MISO while PMW CS is high.
        gpio_write_pin_high(PMW33XX_CS_PIN);
        gpio_set_pin_output(PMW33XX_CS_PIN);
        gpio_write_pin_low(PrimebAll_SENSOR_EN);
        sensor_ready = false;
    }
    // Turn off after blanking; I2C pull-ups are on the switched OLED rail.
    oled_off();
    gpio_write_pin_low(PrimebAll_OLED_EN);
    power_allowed = false;
    primeball_pointer_release_all(&pointer);
    memset(held_codes,0,sizeof(held_codes));
    memset(&incoming_ui,0,sizeof(incoming_ui));ui_received=false;
    motion_x=motion_y=display_dx=display_dy=0;
}

static void set_allowed(bool allow) {
    if (power_allowed == allow) return;
    if (!allow) { power_off(); return; }
    gpio_write_pin_high(PrimebAll_OLED_EN);
    wait_ms(5);
    oled_init(OLED_ROTATION_270);
    oled_on();
    gpio_write_pin_high(PrimebAll_RGB_EN);
    if (!is_keyboard_left()) {
        gpio_write_pin_low(PrimebAll_SENSOR_RESET);
        gpio_write_pin_high(PrimebAll_SENSOR_EN);
    }
    // CT=10nF gives about 26.6ms nominal rise. Keep data disabled during ramp.
    wait_ms(60);
    if (!is_keyboard_left()) gpio_write_pin_high(PrimebAll_SENSOR_RESET);
    gpio_write_pin_high(PrimebAll_RGB_OE_ENABLE);
    // Send a black frame before permitting effects on the freshly powered rail.
    rgb_matrix_update_pwm_buffers();
    power_allowed = true;
}

void keyboard_pre_init_kb(void) {
    const pin_t outputs[] = {PrimebAll_SENSOR_EN, PrimebAll_SENSOR_RESET, PrimebAll_OLED_EN, PrimebAll_RGB_EN, PrimebAll_RGB_OE_ENABLE, PrimebAll_TRRS_EN};
    for (uint8_t i=0; i<sizeof(outputs)/sizeof(outputs[0]); ++i) {
        gpio_write_pin_low(outputs[i]); gpio_set_pin_output(outputs[i]);
    }
    // Initially off in hardware. QMK OLED init may NACK until configured power-on.
    gpio_set_pin_input(PrimebAll_USB_FAULT);
    keyboard_pre_init_user();
}

static void power_sync(uint8_t n,const void *in,uint8_t out_n,void *out) {
    if(n!=sizeof(power_command_t)||out_n!=sizeof(power_reply_t))return;
    const power_command_t *p=in;
    remote_allowed=p->allow==1 && p->mode==PB_POWER_SINGLE;
    // A peripheral never drives the cable power rail.
    gpio_write_pin_low(PrimebAll_TRRS_EN);
    last_power_rx=timer_read32();
    power_reply_t reply={local_configured(),!gpio_read_pin(PrimebAll_TRRS_EN),power_fault};
    memcpy(out,&reply,sizeof(reply));
}

void keyboard_post_init_kb(void) {
    transaction_register_rpc(PrimebAll_POWER_SYNC, power_sync);
    transaction_register_rpc(PrimebAll_UI_SYNC,ui_sync);
    if(is_keyboard_master()){
        primeball_pointer_load(&pointer,eeconfig_read_kb());
        cpi=pointer.cpi;pointing_device_set_cpi(cpi);
        set_auto_mouse_layer(9);
        set_auto_mouse_enable(pointer.auto_enabled);
    }
    last_power_rx = timer_read32();
    keyboard_post_init_user();
}

void housekeeping_task_kb(void) {
    primeball_rs485_resume_rx_if_idle();
    bool configured=local_configured();
    if (!gpio_read_pin(PrimebAll_USB_FAULT)) {
        power_fault=true;fault_until=timer_read32();
        gpio_write_pin_low(PrimebAll_TRRS_EN);power_off();
    }
    if (power_fault && timer_elapsed32(fault_until)>=1000 && gpio_read_pin(PrimebAll_USB_FAULT)) power_fault=false;
    if (is_keyboard_master()) {
        set_allowed(configured&&!power_fault);
        if (!configured || power_fault) gpio_write_pin_low(PrimebAll_TRRS_EN);
        else if (!gpio_read_pin(PrimebAll_TRRS_EN)) {
            // Limit the LED frame before feeding and starting the other module.
            primeball_flush_power_budget();gpio_write_pin_high(PrimebAll_TRRS_EN);
        }
        if(timer_elapsed32(last_power_sync)>=20) {
            last_power_sync=timer_read32();
            power_command_t cmd={configured&&!power_fault,PB_POWER_SINGLE};power_reply_t reply={0};
            (void)transaction_rpc_exec(PrimebAll_POWER_SYNC,sizeof(cmd),&cmd,sizeof(reply),&reply);
        }
    } else {
        gpio_write_pin_low(PrimebAll_TRRS_EN);
        bool fresh=timer_elapsed32(last_power_rx)<=100;
        set_allowed(remote_allowed&&fresh&&!power_fault);
    }
    bool connected=is_transport_connected();
    if(transport_was_connected&&!connected){
        primeball_pointer_release_all(&pointer);memset(held_codes,0,sizeof(held_codes));
    }
    transport_was_connected=connected;
    if(settings_dirty&&timer_elapsed32(settings_changed)>=1000)settings_flush();
    update_ui_link();housekeeping_task_user();
}

// Delay PMW power/initialisation until the host has configured USB.
// Uses the pinned upstream PMW driver; no third-party SROM blob is redistributed.
bool pointing_device_driver_init(void) { return true; }
report_mouse_t pointing_device_driver_get_report(report_mouse_t report) {
    if (!power_allowed || is_keyboard_left()) return report;
    if (!sensor_ready) {
        if (last_sensor_init && timer_elapsed32(last_sensor_init) < 1000) return report;
        last_sensor_init = timer_read32();
        sensor_ready = pmw33xx_init(0);
        if (sensor_ready) pmw33xx_set_cpi(0, cpi);
        return report;
    }
    report=pmw33xx_get_report(report);
    motion_x+=report.x;motion_y+=report.y;
    // Bound the accumulator during a disconnected/paused OLED.
    if(motion_x>32767)motion_x=32767;
    if(motion_x< -32767)motion_x=-32767;
    if(motion_y>32767)motion_y=32767;
    if(motion_y< -32767)motion_y=-32767;
    return report;
}
uint16_t pointing_device_driver_get_cpi(void) { return cpi; }
void pointing_device_driver_set_cpi(uint16_t value) {
    cpi = value < 100 ? 100 : value > 12000 ? 12000 : (value/100)*100;
    if (sensor_ready) pmw33xx_set_cpi(0,cpi);
}

bool is_mouse_record_kb(uint16_t keycode,keyrecord_t *record) {
    if(keycode==PrimebAll_SCROLL||keycode==PrimebAll_CPI_UP||keycode==PrimebAll_CPI_DOWN||
       keycode==PrimebAll_SCROLL_UP||keycode==PrimebAll_SCROLL_DOWN)return true;
    return is_mouse_record_user(keycode,record);
}
bool process_record_kb(uint16_t keycode, keyrecord_t *record) {
    bool scroll_release=false;
    if(record->event.key.row<MATRIX_ROWS && record->event.key.col<MATRIX_COLS) {
        uint8_t index=record->event.key.row*MATRIX_COLS+record->event.key.col;
        held_codes[index]=record->event.pressed?keycode:0;
        // Match release by physical position even when a layer/keymap changed.
        if(!record->event.pressed)scroll_release=primeball_pointer_hold(&pointer,index,false,keycode==PrimebAll_SCROLL);
    }
    if(scroll_release)return false;
    if (!process_record_user(keycode,record)) return false;
    if(keycode==PrimebAll_AUTO_MOUSE){
        if(record->event.pressed){
            pointer.auto_enabled=!get_auto_mouse_enable();
            if(!pointer.auto_enabled)auto_mouse_layer_off();
            set_auto_mouse_enable(pointer.auto_enabled);settings_change();
        }
        return false;
    }
    if(keycode==PrimebAll_SCROLL){
        if(record->event.pressed&&record->event.key.row<MATRIX_ROWS&&record->event.key.col<MATRIX_COLS)
            primeball_pointer_hold(&pointer,record->event.key.row*MATRIX_COLS+record->event.key.col,true,true);
        return false;
    }
    if(keycode==PrimebAll_CPI_UP||keycode==PrimebAll_CPI_DOWN){
        if(record->event.pressed){
            primeball_pointer_cpi(&pointer,keycode==PrimebAll_CPI_UP);
            cpi=pointer.cpi;pointing_device_set_cpi(cpi);settings_change();
        }
        return false;
    }
    if(keycode==PrimebAll_SCROLL_UP||keycode==PrimebAll_SCROLL_DOWN){
        if(record->event.pressed){primeball_pointer_speed(&pointer,keycode==PrimebAll_SCROLL_UP);settings_change();}
        return false;
    }
    return true;
}
report_mouse_t pointing_device_task_kb(report_mouse_t report) {
    int8_t h,v;
    primeball_pointer_motion(&pointer,report.x,report.y,timer_read32(),&h,&v);
    if(primeball_pointer_active(&pointer)){
        // Replace both wheel axes: a gesture can NEVER produce diagonal scrolling.
        report.h=h;report.v=v;report.x=report.y=0;
    }
    return pointing_device_task_user(report);
}

// The final RGB driver applies a frame-wide current budget after user indicators.
// No LED index is reserved or disabled. The gate also covers suspend and USB setup.
bool ball47_rgb_power_ready(void) { return power_allowed; }
bool rgb_matrix_indicators_advanced_kb(uint8_t min, uint8_t max) {
    return rgb_matrix_indicators_advanced_user(min,max);
}

bool oled_task_kb(void) {
    if(!power_allowed || !oled_task_user())return false;
    if(timer_elapsed32(last_oled)<33)return false;
    last_oled=timer_read32();
    ui_packet_t p={0};bool fresh=true;
    if(is_keyboard_master())p=central_ui();
    else {fresh=ui_received&&timer_elapsed32(last_ui_rx)<600;
    if(fresh)p=incoming_ui;}
    primeball_display_t d={0};memcpy(d.codes,p.codes,sizeof(d.codes));
    d.layer=p.layer;d.usb_left=p.usb_left;d.auto_enabled=p.auto_enabled;
    d.auto_active=p.auto_active;d.link=fresh&&is_transport_connected();
    d.sensor_ready=sensor_ready;d.cpi=p.cpi;
    d.scroll_active=p.scroll_active;d.scroll_axis=p.scroll_axis;d.scroll_divisor=p.scroll_divisor;
    if(timer_elapsed32(last_motion_frame)>=33){
        display_dx=(int16_t)motion_x;display_dy=(int16_t)motion_y;
        motion_x=motion_y=0;last_motion_frame=timer_read32();
    }
    d.dx=display_dx;d.dy=display_dy;
    uint8_t frame[PRIMEBALL_DISPLAY_BYTES];
    primeball_render(frame,is_keyboard_left(),&d,timer_read32(),display_key_label);
    oled_write_raw((const char *)frame,sizeof(frame));return false;
}

void suspend_power_down_kb(void) { settings_flush();remote_allowed=false;gpio_write_pin_low(PrimebAll_TRRS_EN);power_off(); suspend_power_down_user(); }
void suspend_wakeup_init_kb(void) { suspend_wakeup_init_user(); }
#ifdef RGB_MATRIX_ENABLE
led_config_t g_led_config = {
{{0,1,2,3,4,5,6},{7,8,9,10,11,12,13},{14,15,16,17,18,19,20},{21,22,23,24,NO_LED,NO_LED,NO_LED},{25,26,27,28,29,30,31},{32,33,34,35,36,37,38},{39,40,41,42,43,44,45},{46,NO_LED,NO_LED,NO_LED,NO_LED,NO_LED,NO_LED}},
{{11,20},{11,30},{11,41},{23,16},{23,27},{23,38},{35,10},{35,21},{35,31},{48,8},{48,19},{48,30},{60,13},{60,24},{60,34},{72,16},{72,26},{72,37},{35,42},{48,40},{11,52},{23,48},{59,47},{72,49},{84,52},{157,16},{157,26},{157,37},{170,13},{170,24},{170,34},{182,8},{182,19},{182,30},{194,10},{194,21},{194,31},{206,16},{206,27},{206,38},{219,20},{219,30},{219,41},{206,48},{219,52},{148,51},{162,48}},
{4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4}
};
#endif
