# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 openpal4esp32s3 contributors

# SDLPAL engine as an ESP-IDF component.
#
# Upstream sources come from refs/sdlpal (git submodule, unmodified).
# SDL itself is not ported: port/sdl/SDL.h + port/sdl_esp.c provide the small
# SDL2 subset the engine core needs. port/video_esp.c replaces video.c, and
# port/stubs_esp.c replaces the AVI and software-MIDI players.

set(SDLPAL_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../refs/sdlpal")
get_filename_component(SDLPAL_ROOT "${SDLPAL_ROOT}" ABSOLUTE)

if(NOT EXISTS "${SDLPAL_ROOT}/main.c")
    message(FATAL_ERROR "refs/sdlpal is missing. Run: git submodule update --init refs/sdlpal")
endif()

# Engine core (mirrors the unix Makefile's top-level sources), minus:
#   video.c video_glsl.c video_gpu.c glslp.c mini_glloader.c  -> port/video_esp.c
#   aviplay.c midi_timidity.c midi_tsf.c                      -> port/stubs_esp.c
#   overlay.c (touch overlay bitmap), sdl_compat/sdl_compat.c (SDL3 only)
# mp3play.c, oggplay.c and opusplay.c build as stubs with PAL_HAS_MP3/OGG/OPUS = 0.
# font.c is replaced by overlay/font.c (see below).
set(SDLPAL_UPSTREAM_SOURCES
    audio.c
    battle.c
    ending.c
    fight.c
    game.c
    global.c
    input.c
    itemmenu.c
    magicmenu.c
    main.c
    map.c
    midi.c
    mp3play.c
    oggplay.c
    opusplay.c
    palcfg.c
    palcommon.c
    paldebug.c
    palette.c
    play.c
    res.c
    resampler.c
    rixplay.cpp
    rngplay.c
    scene.c
    script.c
    sound.c
    text.c
    ui.c
    uibattle.c
    uigame.c
    util.c
    yj1.c
    # adplug: RIX music player and OPL2/OPL3 emulators (MAME, DOSBox, Nuked)
    adplug/binfile.cpp
    adplug/binio.cpp
    adplug/dosbox_opls.cpp
    adplug/emuopls.cpp
    adplug/fprovide.cpp
    adplug/mame_opls.cpp
    adplug/nuked_opl.c
    adplug/player.cpp
    adplug/rix.cpp
    adplug/surroundopl.cpp
)
list(TRANSFORM SDLPAL_UPSTREAM_SOURCES PREPEND "${SDLPAL_ROOT}/")

# fontglyph.h declares the 2MB Unifont table and the 64KB width table as
# writable initialized data, which ESP-IDF can only place in internal RAM.
# Make const copies (*_rom) that stay in flash; overlay/font.c copies them into
# PSRAM at startup. Skipped during IDF's early requirements expansion.
set(SDLPAL_FONTGLYPH_ROM "${CMAKE_CURRENT_BINARY_DIR}/fontglyph_rom.h")
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    set(_fontglyph "${SDLPAL_ROOT}/fontglyph.h")
    if(NOT EXISTS "${SDLPAL_FONTGLYPH_ROM}" OR "${_fontglyph}" IS_NEWER_THAN "${SDLPAL_FONTGLYPH_ROM}")
        file(READ "${_fontglyph}" _glyphs)
        foreach(_pair
                "static unsigned char unicode_font[65536][32] = {|static const unsigned char unicode_font_rom[65536][32] = {"
                "unsigned char font_width[65536] = {|static const unsigned char font_width_rom[65536] = {")
            string(REPLACE "|" ";" _pair "${_pair}")
            list(GET _pair 0 _from)
            list(GET _pair 1 _to)
            string(FIND "${_glyphs}" "${_from}" _pos)
            if(_pos LESS 0)
                message(FATAL_ERROR "fontglyph.h changed upstream: '${_from}' not found")
            endif()
            string(REPLACE "${_from}" "${_to}" _glyphs "${_glyphs}")
        endforeach()
        file(WRITE "${SDLPAL_FONTGLYPH_ROM}" "/* Generated from refs/sdlpal/fontglyph.h by components/sdlpal/CMakeLists.txt */
${_glyphs}")
        unset(_glyphs)
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_fontglyph}")
endif()

idf_component_register(
    SRCS
        ${SDLPAL_UPSTREAM_SOURCES}
        "overlay/font.c"
        "port/sdl_esp.c"
        "port/video_esp.c"
        "port/pal_utils_esp.c"
        "port/stubs_esp.c"
        "port/port_hooks.c"
    INCLUDE_DIRS
        "port"
    PRIV_INCLUDE_DIRS
        "port/sdl"
    REQUIRES
        esp_timer
        esp_psram
        heap
        freertos
        log
    LDFRAGMENTS
        linker.lf
)

# Upstream headers (main.h, global.h, ...) and sdl_compat.h, visible to
# #include "..." only so that names like map.h or text.h never shadow
# anything included with <...>. port/ comes first for pal_config.h.
# SHELL: keeps CMake from merging the repeated -iquote flags.
target_compile_options(${COMPONENT_LIB} PRIVATE
    "SHELL:-iquote \"${CMAKE_CURRENT_LIST_DIR}/port\""
    "SHELL:-iquote \"${SDLPAL_ROOT}\""
    "SHELL:-iquote \"${SDLPAL_ROOT}/sdl_compat\""
    "SHELL:-iquote \"${CMAKE_CURRENT_BINARY_DIR}\""
)

# Upstream is desktop code: don't let IDF's -Werror=all stop the build on its warnings
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wno-error
    -Wno-unused-variable
    -Wno-unused-but-set-variable
    -Wno-unused-function
    -Wno-unused-const-variable
    -Wno-format-truncation
    -Wno-format-overflow
    -Wno-stringop-truncation
    -Wno-char-subscripts
    -Wno-maybe-uninitialized
    -Wno-misleading-indentation
    -Wno-parentheses
    -Wno-dangling-else
    -Wno-unused-but-set-parameter
    -Wno-unused-label
    -Wno-unused-value
    -Wno-sign-compare
    -Wno-implicit-fallthrough
    -Wno-switch
    -Wno-format
    -Wno-array-bounds
    -Wno-stringop-overflow
    -Wno-address
    -Wno-enum-conversion
    -Wno-int-in-bool-context
    -fno-strict-aliasing
    $<$<COMPILE_LANGUAGE:C>:-Wno-pointer-sign>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-class-memaccess>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-dangling-pointer>
)
target_compile_options(${COMPONENT_LIB} PRIVATE
    $<$<COMPILE_LANGUAGE:C>:-std=gnu11>
    $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++17>
)

# main() of the engine becomes sdlpal_main(), started from app_main's task
set_source_files_properties("${SDLPAL_ROOT}/main.c" PROPERTIES COMPILE_DEFINITIONS "main=sdlpal_main")
