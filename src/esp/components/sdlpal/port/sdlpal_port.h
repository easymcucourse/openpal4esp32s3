/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/**
 * @file sdlpal_port.h
 * Interface between the SDLPAL engine component and the ESP32 board layer.
 *
 * The engine side (this component: SDL shim, video driver) calls the
 * SDLPAL_Port_* hooks. The board layer (src/esp/main) overrides them with
 * strong symbols as drivers come up; the weak defaults in port_hooks.c do
 * nothing, so the engine links and runs headless without any driver.
 *
 * Static linking caveat: an object file in the board component is only
 * linked if something references a symbol it defines that is still
 * undefined. The weak defaults already satisfy the hooks, so a driver file
 * that only defines hooks is silently left out and the weak default wins.
 * Each driver therefore has an init function that app_main calls
 * (lcd_init(), i2s_audio_init(), ...); check with nm that the hooks are 'T'.
 *
 * Threading: the engine runs in one FreeRTOS task. Hooks marked [game task]
 * are called from it. SDLPAL_PushKey() and SDLPAL_AudioRender() may be called
 * from any other task.
 */

#ifndef SDLPAL_PORT_H
#define SDLPAL_PORT_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Game picture: 320x200, 8 bits per pixel, indexed by a 256-color palette */
#define SDLPAL_SCREEN_WIDTH   320
#define SDLPAL_SCREEN_HEIGHT  200

/** Entry point of the upstream engine (main.c main(), renamed at compile time). */
int sdlpal_main(int argc, char **argv);

/* ------------------------------------------------------------------ */
/* Hooks implemented by the board (weak defaults in port_hooks.c)      */
/* ------------------------------------------------------------------ */

/**
 * [game task] Draw a rectangle of the 320x200 game picture.
 * @param src     top-left source pixel (palette indices); NULL draws black
 * @param pitch   bytes between source rows
 * @param x, y    top-left destination position in the 320x200 picture
 * @param w, h    size; the rectangle is always inside the picture
 * @param pal565  256-entry RGB565 palette, byte-swapped for SPI panels
 */
void SDLPAL_Port_DrawRect(const uint8_t *src, int pitch, int x, int y, int w, int h, const uint16_t *pal565);

/** [game task] End of a frame: all rows drawn since the last call may be flushed. */
void SDLPAL_Port_Present(void);

/** [game task] Called before the engine drains its event queue; push input here if polled. */
void SDLPAL_Port_PollInput(void);

/**
 * [game task] Open the audio output. The board then calls SDLPAL_AudioRender()
 * periodically (normally from its I2S task) once unpaused.
 * @param freq      sample rate in Hz
 * @param channels  1 or 2 (interleaved)
 * @param samples   frames per SDLPAL_AudioRender() call that the engine expects
 * @return false if there is no audio output (the game then runs silent)
 */
bool SDLPAL_Port_AudioOpen(int freq, int channels, int samples);

/** [game task] Start (false) or stop (true) calling SDLPAL_AudioRender(). */
void SDLPAL_Port_AudioPause(bool pause_on);

/** [game task] Close the audio output; SDLPAL_AudioRender() must not be called afterwards. */
void SDLPAL_Port_AudioClose(void);

/* ------------------------------------------------------------------ */
/* Functions the board may call                                         */
/* ------------------------------------------------------------------ */

/**
 * [any task] Key press or release. scancode is a USB HID keyboard usage ID
 * (the same numbering as SDL2 scancodes), e.g. 0x52 = Up, 0x28 = Enter.
 */
void SDLPAL_PushKey(uint16_t scancode, bool pressed);

/** [any task] Ask the engine to quit (as if the window was closed). */
void SDLPAL_PushQuit(void);

/**
 * [audio task] Produce the next block of interleaved signed 16-bit samples.
 * @param buf     output buffer
 * @param frames  number of frames; at most the `samples` given to SDLPAL_Port_AudioOpen()
 * Writes silence while the device is paused or closed.
 */
void SDLPAL_AudioRender(int16_t *buf, int frames);

#ifdef __cplusplus
}
#endif

#endif /* SDLPAL_PORT_H */
