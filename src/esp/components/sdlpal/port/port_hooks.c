/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/**
 * @file port_hooks.c
 * Weak default implementations of the board hooks (see sdlpal_port.h).
 * The board layer overrides them as its drivers come up.
 */

#include "sdlpal_port.h"

__attribute__((weak)) void SDLPAL_Port_DrawRect(const uint8_t *src, int pitch, int x, int y, int w, int h, const uint16_t *pal565)
{
	(void)src;
	(void)pitch;
	(void)x;
	(void)y;
	(void)w;
	(void)h;
	(void)pal565;
}

__attribute__((weak)) void SDLPAL_Port_Present(void)
{
}

__attribute__((weak)) void SDLPAL_Port_PollInput(void)
{
}

__attribute__((weak)) bool SDLPAL_Port_AudioOpen(int freq, int channels, int samples)
{
	(void)freq;
	(void)channels;
	(void)samples;
	return false;
}

__attribute__((weak)) void SDLPAL_Port_AudioPause(bool pause_on)
{
	(void)pause_on;
}

__attribute__((weak)) void SDLPAL_Port_AudioClose(void)
{
}
