/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/** @file i2s_audio.h I2S audio output (provides SDLPAL_Port_AudioOpen / Pause / Close). */

#ifndef I2S_AUDIO_H
#define I2S_AUDIO_H

#include <stdbool.h>

/**
 * Prepare the audio driver. Call from app_main before the engine starts; the
 * I2S channel itself is opened when the engine calls SDLPAL_Port_AudioOpen().
 */
bool i2s_audio_init(void);

#endif /* I2S_AUDIO_H */
