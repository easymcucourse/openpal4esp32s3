/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/**
 * @file stubs_esp.c
 * Replacements for upstream features the ESP32-S3 build leaves out:
 *
 * - aviplay.c: AVI cutscenes exist only in the Windows 95 release; the DOS
 *   release has none, and PAL_PlayAVI() returning FALSE makes the engine
 *   fall back to the DOS RNG animations.
 * - midi_timidity.c / midi_tsf.c: software MIDI synths need a sound bank
 *   and a lot of RAM; DOS music is RIX (OPL), which is built.
 */

#include "main.h"

VOID
PAL_AVIInit(
	VOID
)
{
}

VOID
PAL_AVIShutdown(
	VOID
)
{
}

BOOL
PAL_PlayAVI(
	const char *lpszPath
)
{
	(void)lpszPath;
	return FALSE;
}

void SDLCALL
AVI_FillAudioBuffer(
	void    *udata,
	uint8_t *stream,
	int      len
)
{
	(void)udata;
	(void)stream;
	(void)len;
}

void *
AVI_GetPlayState(
	void
)
{
	return NULL;
}

LPAUDIOPLAYER
TIMIDITY_Init(
	VOID
)
{
	return NULL;
}

LPAUDIOPLAYER
TSF_Init(
	VOID
)
{
	return NULL;
}
