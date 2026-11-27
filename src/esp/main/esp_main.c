/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/**
 * @file esp_main.c
 * openpal4esp32s3 entry point.
 *
 * Brings up the LCD and the USB keyboard, mounts the SD card, writes an
 * ESP32-friendly sdlpal.cfg if there is none, and runs SDLPAL's main() in its
 * own task (large stack in PSRAM, core 1). Audio output is opened by the
 * engine itself through SDLPAL_Port_AudioOpen() (i2s_audio.c).
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/stat.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"

#include "sdlpal_port.h"
#include "i2s_audio.h"
#include "lcd_ili9341.h"
#include "storage.h"
#include "usb_keyboard.h"

static const char *TAG = "openpal";

/* Must match PAL_PREFIX in components/sdlpal/port/pal_config.h */
#define PAL_DATA_DIR STORAGE_MOUNT_POINT "/PAL"

#define SDLPAL_TASK_STACK  (64 * 1024)
#define SDLPAL_TASK_PRIO   5
#define SDLPAL_TASK_CORE   1

/*
 * Written to PAL/sdlpal.cfg when it does not exist. SDLPAL's built-in
 * defaults (44.1kHz stereo, surround OPL, best resampler) are made for PCs;
 * these keep the OPL emulation and mixing cheap on the ESP32-S3.
 */
static const char s_default_cfg[] =
	"# sdlpal.cfg written by openpal4esp32s3 (edit freely; see SDLPAL docs)\n"
	"SampleRate=22050\n"
	"OPLSampleRate=22050\n"
	"Stereo=0\n"
	"UseSurroundOPL=0\n"
	"OPLCore=DBINT\n"
	"OPLChip=OPL2\n"
	"ResampleQuality=0\n"
	"AudioBufferSize=512\n"
	"Music=RIX\n"
	"CD=NONE\n"
	"KeepAspectRatio=1\n"
	"EnableKeyRepeat=0\n"
	"LogLevel=3\n";

static void log_heap(const char *when)
{
	ESP_LOGI(TAG, "heap %s: internal %u free (largest %u), psram %u free (largest %u)",
	         when,
	         (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
	         (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
	         (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
	         (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
}

static bool check_game_data(void)
{
	/* A few files every DOS release has; SDLPAL itself reports anything else missing */
	static const char *const required[] = { "fbp.mkf", "mgo.mkf", "sss.mkf", "data.mkf" };
	char path[64];
	struct stat st;
	bool ok = true;
	size_t i;

	for (i = 0; i < sizeof(required) / sizeof(required[0]); i++) {
		snprintf(path, sizeof(path), "%s/%s", PAL_DATA_DIR, required[i]);
		if (stat(path, &st) != 0) {
			ESP_LOGE(TAG, "missing %s", path);
			ok = false;
		}
	}
	return ok;
}

static void write_default_config(void)
{
	const char *path = PAL_DATA_DIR "/sdlpal.cfg";
	struct stat st;
	FILE *fp;

	if (stat(path, &st) == 0) return;

	fp = fopen(path, "w");
	if (fp == NULL) {
		ESP_LOGW(TAG, "cannot create %s; using SDLPAL defaults", path);
		return;
	}
	fputs(s_default_cfg, fp);
	fclose(fp);
	ESP_LOGI(TAG, "wrote default %s", path);
}

static void sdlpal_task(void *arg)
{
	char *argv[] = { "sdlpal", NULL };
	int ret;

	(void)arg;

	ESP_LOGI(TAG, "starting engine");
	ret = sdlpal_main(1, argv);
	ESP_LOGW(TAG, "engine returned %d", ret);
	log_heap("after engine");
	ESP_LOGI(TAG, "stack high water mark: %u bytes", (unsigned)uxTaskGetStackHighWaterMark(NULL));

	/* M5: return to a launcher instead */
	vTaskDelay(pdMS_TO_TICKS(3000));
	esp_restart();
}

void app_main(void)
{
	ESP_LOGI(TAG, "openpal4esp32s3");
	log_heap("at boot");

	if (!lcd_init()) {
		ESP_LOGE(TAG, "LCD init failed; continuing without display");
	}

	if (!i2s_audio_init()) {
		ESP_LOGE(TAG, "audio init failed; the game will be silent");
	}

#if USE_USB_KEYBOARD
	if (!usb_keyboard_init()) {
		ESP_LOGE(TAG, "USB keyboard init failed; continuing without input");
	}
#endif

	if (!storage_init()) {
		ESP_LOGE(TAG, "SD card not mounted; put the PAL DOS data in " PAL_DATA_DIR);
		return;
	}

	if (!check_game_data()) {
		ESP_LOGE(TAG, "copy the files of the PAL DOS release into " PAL_DATA_DIR);
		return;
	}

	write_default_config();
	log_heap("before engine");

	if (xTaskCreatePinnedToCoreWithCaps(sdlpal_task, "sdlpal", SDLPAL_TASK_STACK, NULL,
	                                    SDLPAL_TASK_PRIO, NULL, SDLPAL_TASK_CORE,
	                                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
		ESP_LOGE(TAG, "failed to create engine task");
	}
}
