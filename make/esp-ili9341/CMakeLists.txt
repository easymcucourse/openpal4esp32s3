# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 openpal4esp32s3 contributors

cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED BOARD)
    if(DEFINED ENV{BOARD})
        set(BOARD $ENV{BOARD})
    else()
        set(BOARD "ili9341")
    endif()
endif()

if(NOT BOARD STREQUAL "ili9341")
    message(FATAL_ERROR "Only BOARD=ili9341 is supported for now")
endif()

set(OPENPAL4ESP_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
get_filename_component(OPENPAL4ESP_ROOT "${OPENPAL4ESP_ROOT}" ABSOLUTE)

if(NOT EXISTS "${OPENPAL4ESP_ROOT}/refs/sdlpal/main.c")
    message(FATAL_ERROR "refs/sdlpal is missing. Run: git submodule update --init refs/sdlpal")
endif()

# Board defaults; idf.py writes the resulting full config to ./sdkconfig (git-ignored)
set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.${BOARD}")

set(EXTRA_COMPONENT_DIRS "${OPENPAL4ESP_ROOT}/src/esp/components")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(openpal4esp32s3_${BOARD})
