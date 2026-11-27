# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 openpal4esp32s3 contributors

set(OPENPAL4ESP_MAIN_SRC "${OPENPAL4ESP_ROOT}/src/esp/main")

idf_component_register(
    SRCS
        "${OPENPAL4ESP_MAIN_SRC}/esp_main.c"
        "${OPENPAL4ESP_MAIN_SRC}/storage.c"
        "${OPENPAL4ESP_MAIN_SRC}/lcd_ili9341.c"
        "${OPENPAL4ESP_MAIN_SRC}/i2s_audio.c"
        "${OPENPAL4ESP_MAIN_SRC}/usb_keyboard.c"
    INCLUDE_DIRS
        "${OPENPAL4ESP_MAIN_SRC}"
    REQUIRES
        sdlpal
        fatfs
        sdmmc
        esp_driver_sdmmc
        esp_psram
        esp_system
        esp_lcd
        esp_driver_spi
        esp_driver_gpio
        esp_driver_i2s
        usb
)

target_compile_options(${COMPONENT_LIB} PRIVATE
    -include "${OPENPAL4ESP_MAIN_SRC}/board_${BOARD}.h")

message(STATUS "openpal4esp32s3: BOARD=${BOARD}")
