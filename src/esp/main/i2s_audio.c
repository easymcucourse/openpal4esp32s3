/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Copyright (C) 2026 openpal4esp32s3 contributors
 *
 * Structure adapted from tiny386hen esp/main/i2s.c
 * (Copyright (c) 2024-2025, Chunhui He, BSD-3-Clause; see
 * copyright/TINY386HEN-LICENSE.txt).
 */

/**
 * @file i2s_audio.c
 * I2S audio output: implements SDLPAL_Port_AudioOpen / Pause / Close.
 *
 * A task on core 0 asks the engine for blocks of samples
 * (SDLPAL_AudioRender(), which runs SDLPAL's mixer: RIX/OPL music + VOC
 * sound) and writes them to an I2S DAC as 16-bit stereo. Mono engine output
 * is duplicated to both channels. The engine itself runs on core 1, so the
 * OPL emulation does not slow the game down.
 */

#include <stdbool.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/i2s_std.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

#include "sdlpal_port.h"

static const char *TAG = "i2s";

#ifndef I2S_VOLUME_PERCENT
#define I2S_VOLUME_PERCENT 100
#endif

#define AUDIO_TASK_STACK  (16 * 1024)   /* SDLPAL mixer + RIX player + OPL emulator */
#define AUDIO_TASK_PRIO   10
#define AUDIO_TASK_CORE   0
#define DMA_FRAMES        256
#define DMA_DESCS         6

static i2s_chan_handle_t s_tx;
static TaskHandle_t s_task;
static SemaphoreHandle_t s_task_done;
static volatile bool s_stop;
static int s_channels;
static int s_frames;   /* frames per SDLPAL_AudioRender() call */

static void audio_task(void *arg)
{
	/* Engine block (mono or stereo) and the stereo block written to I2S */
	int16_t *in = heap_caps_malloc((size_t)s_frames * s_channels * sizeof(int16_t), MALLOC_CAP_INTERNAL);
	int16_t *out = heap_caps_malloc((size_t)s_frames * 2 * sizeof(int16_t), MALLOC_CAP_INTERNAL);

	(void)arg;

	if (in == NULL || out == NULL) {
		ESP_LOGE(TAG, "no memory for audio buffers");
	} else {
		ESP_LOGI(TAG, "audio task on core %d", xPortGetCoreID());
		while (!s_stop) {
			size_t written;
			int i;

			SDLPAL_AudioRender(in, s_frames);
			for (i = 0; i < s_frames; i++) {
				int32_t l = in[i * s_channels];
				int32_t r = (s_channels == 2) ? in[i * 2 + 1] : l;
				out[i * 2] = (int16_t)(l * I2S_VOLUME_PERCENT / 100);
				out[i * 2 + 1] = (int16_t)(r * I2S_VOLUME_PERCENT / 100);
			}
			i2s_channel_write(s_tx, out, (size_t)s_frames * 2 * sizeof(int16_t), &written, portMAX_DELAY);
		}
	}

	heap_caps_free(in);
	heap_caps_free(out);
	xSemaphoreGive(s_task_done);
	vTaskDelete(NULL);
}

bool i2s_audio_init(void)
{
	/* Referencing this from app_main also makes the linker pull in this file,
	 * so the SDLPAL_Port_Audio* hooks below replace the weak defaults. */
	if (s_task_done == NULL) s_task_done = xSemaphoreCreateBinary();
	if (s_task_done == NULL) return false;
	ESP_LOGI(TAG, "I2S pins BCLK=%d WS=%d DOUT=%d", I2S_BCLK_GPIO, I2S_WS_GPIO, I2S_DOUT_GPIO);
	return true;
}

bool SDLPAL_Port_AudioOpen(int freq, int channels, int samples)
{
	i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
	i2s_std_config_t std_cfg = {
		.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG((uint32_t)freq),
		.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
		.gpio_cfg = {
			.mclk = I2S_MCLK_GPIO < 0 ? I2S_GPIO_UNUSED : I2S_MCLK_GPIO,
			.bclk = I2S_BCLK_GPIO,
			.ws = I2S_WS_GPIO,
			.dout = I2S_DOUT_GPIO,
			.din = I2S_GPIO_UNUSED,
			.invert_flags = {
				.mclk_inv = false,
				.bclk_inv = false,
				.ws_inv = false,
			},
		},
	};
	esp_err_t err;

	if (s_tx != NULL) return false;
	if (channels < 1 || channels > 2 || samples <= 0) return false;

	chan_cfg.dma_desc_num = DMA_DESCS;
	chan_cfg.dma_frame_num = DMA_FRAMES;
	chan_cfg.auto_clear = true;   /* silence instead of repeating the last block on underrun */

	err = i2s_new_channel(&chan_cfg, &s_tx, NULL);
	if (err == ESP_OK) err = i2s_channel_init_std_mode(s_tx, &std_cfg);
	if (err == ESP_OK) err = i2s_channel_enable(s_tx);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "I2S setup failed: %s", esp_err_to_name(err));
		if (s_tx != NULL) {
			i2s_del_channel(s_tx);
			s_tx = NULL;
		}
		return false;
	}

	s_channels = channels;
	s_frames = samples;
	s_stop = false;

	if (s_task_done == NULL ||
	    xTaskCreatePinnedToCore(audio_task, "audio", AUDIO_TASK_STACK, NULL,
	                            AUDIO_TASK_PRIO, &s_task, AUDIO_TASK_CORE) != pdPASS) {
		ESP_LOGE(TAG, "failed to start audio task");
		i2s_channel_disable(s_tx);
		i2s_del_channel(s_tx);
		s_tx = NULL;
		return false;
	}

	ESP_LOGI(TAG, "I2S %d Hz, engine %d ch, %d frames/block, volume %d%%",
	         freq, channels, samples, I2S_VOLUME_PERCENT);
	return true;
}

void SDLPAL_Port_AudioPause(bool pause_on)
{
	/* SDLPAL_AudioRender() already returns silence while the engine is paused */
	(void)pause_on;
}

void SDLPAL_Port_AudioClose(void)
{
	if (s_tx == NULL) return;

	s_stop = true;
	xSemaphoreTake(s_task_done, portMAX_DELAY);
	s_task = NULL;

	i2s_channel_disable(s_tx);
	i2s_del_channel(s_tx);
	s_tx = NULL;
}
