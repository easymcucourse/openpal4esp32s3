/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/**
 * @file pal_config.h
 * SDLPAL platform configuration for ESP32-S3 (included by upstream common.h).
 * Same role as 3ds/pal_config.h or unix/pal_config.h upstream.
 */

#ifndef PAL_CONFIG_H
# define PAL_CONFIG_H

/* Game data, saves and sdlpal.cfg on the SD card. Overridable at build time. */
# ifndef PAL_PREFIX
#  define PAL_PREFIX            "/sdcard/PAL/"
# endif
# define PAL_SAVE_PREFIX       PAL_PREFIX
# define PAL_CONFIG_PREFIX     PAL_PREFIX
# define PAL_SCREENSHOT_PREFIX PAL_PREFIX

/* FATFS does not care about case, so skip upstream's scandir() fallback */
# define PAL_FILESYSTEM_IGNORE_CASE 1

/* UTIL_Platform_* and friends come from port/pal_utils_esp.c */
# define PAL_HAS_PLATFORM_SPECIFIC_UTILS 1

/* Input: keyboard only (USB HID keyboard or board buttons mapped to keys) */
# define PAL_HAS_JOYSTICKS     0
# define PAL_HAS_MOUSE         0
# define PAL_HAS_TOUCH         0

/* Audio: DOS RIX music (OPL emulation in adplug) and VOC sound effects only */
# define PAL_HAS_MP3           0
# define PAL_HAS_OGG           0
# define PAL_HAS_OPUS          0
# define PAL_HAS_NATIVEMIDI    0
# define PAL_HAS_SDLCD         0
# define PLATFORM_DEFAULT_SAMPLERATE    22050
# define PAL_AUDIO_DEFAULT_BUFFER_SIZE  512

/* Video: 8bpp software surfaces, no shaders, no GPU */
# define PAL_HAS_GLSL          0
# define PAL_HAS_SDL_GPU       0
# define PAL_HAS_CONFIG_PAGE   0
# define PAL_SCALE_SCREEN      FALSE

# define PAL_DEFAULT_WINDOW_WIDTH   320
# define PAL_DEFAULT_WINDOW_HEIGHT  240
# define PAL_DEFAULT_TEXTURE_WIDTH  320
# define PAL_DEFAULT_TEXTURE_HEIGHT 200

# define PAL_VIDEO_INIT_FLAGS  0
# define PAL_SDL_INIT_FLAGS    (SDL_INIT_VIDEO | SDL_INIT_AUDIO)

# define PAL_PLATFORM          "ESP32-S3"
# define PAL_CREDIT            "openpal4esp32s3"
# define PAL_PORTYEAR          "2026"

/* Keep large local arrays off the (PSRAM) task stack */
# define PAL_LARGE             static

#endif
