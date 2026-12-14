BOARD = GENERIC_RP_RP2040
SERIAL_DRIVER = vendor
WS2812_DRIVER = vendor
RGB_MATRIX_ENABLE = yes
RGB_MATRIX_DRIVER = custom
OLED_ENABLE = yes
OLED_DRIVER = ssd1306
POINTING_DEVICE_ENABLE = yes
POINTING_DEVICE_DRIVER = custom
SPI_DRIVER_REQUIRED = yes
LTO_ENABLE = no
SRC += drivers/sensors/pmw3360.c drivers/sensors/pmw33xx_common.c
OPT_DEFS += -DPOINTING_DEVICE_DRIVER_pmw3360

WS2812_DRIVER_REQUIRED = yes
SRC += led_power.c

SRC += primeball_display.c quantum/keycode_string.c
OPT_DEFS += -DKEYCODE_STRING_ENABLE=1

SRC += primeball_pointer.c

SRC += primeball_usb_task.c
LDFLAGS += -Wl,--wrap=protocol_pre_task

SRC += primeball_boot2.c
LDFLAGS += -L$(TOP_DIR)/platforms/chibios/boards/common/ld
LDFLAGS += -Wl,--wrap=BOOT2_ROM

CUSTOM_MATRIX = lite
SRC += matrix.c
