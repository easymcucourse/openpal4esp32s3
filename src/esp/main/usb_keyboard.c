/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Copyright (C) 2026 openpal4esp32s3 contributors
 *
 * USB host / HID setup and boot-keyboard report diffing adapted from
 * tiny386hen esp/main/usb_input.c (Copyright (c) 2024-2025, Chunhui He,
 * BSD-3-Clause; see copyright/TINY386HEN-LICENSE.txt).
 */

/**
 * @file usb_keyboard.c
 * USB HID keyboard on the ESP32-S3 OTG port, feeding SDLPAL.
 *
 * Boot-protocol keyboard reports are compared with the previous report and
 * every press/release is passed to SDLPAL_PushKey() with its HID usage ID,
 * which is also the SDL2 scancode the engine expects. Modifier bits become
 * the usages 0xE0..0xE7 (LCtrl, LShift, LAlt, LGui, RCtrl, ...). Hubs work
 * through the USB host library. Mice are ignored: SDLPAL is keyboard-only.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "esp_intr_alloc.h"
#include "esp_log.h"
#include "usb/usb_host.h"
#include "usb/hid_host.h"
#include "usb/hid_usage_keyboard.h"

#include "sdlpal_port.h"
#include "usb_keyboard.h"

static const char *TAG = "usb_kbd";

typedef struct {
	hid_host_device_handle_t handle;
	hid_host_driver_event_t event;
} usb_app_event_t;

static QueueHandle_t s_app_events;
static bool s_started;

/* Last report, per keyboard (a second keyboard simply shares the state) */
static uint8_t s_prev_keys[HID_KEYBOARD_KEY_MAX];
static uint8_t s_prev_mod;

static bool key_found(const uint8_t *keys, uint8_t key)
{
	int i;

	for (i = 0; i < HID_KEYBOARD_KEY_MAX; i++) {
		if (keys[i] == key) return true;
	}
	return false;
}

static void release_all_keys(void)
{
	int i;

	for (i = 0; i < 8; i++) {
		if (s_prev_mod & (1 << i)) SDLPAL_PushKey((uint16_t)(0xE0 + i), false);
	}
	for (i = 0; i < HID_KEYBOARD_KEY_MAX; i++) {
		if (s_prev_keys[i] > HID_KEY_ERROR_UNDEFINED) SDLPAL_PushKey(s_prev_keys[i], false);
	}
	s_prev_mod = 0;
	memset(s_prev_keys, 0, sizeof(s_prev_keys));
}

static void keyboard_report(const uint8_t *data, int length)
{
	const hid_keyboard_input_report_boot_t *report;
	uint8_t mod;
	int i;

	if (length < (int)sizeof(hid_keyboard_input_report_boot_t)) return;

	report = (const hid_keyboard_input_report_boot_t *)data;
	mod = report->modifier.val;

	/* Phantom state (too many keys held): keep the previous state */
	if (report->key[0] == HID_KEY_ROLLOVER) return;

	for (i = 0; i < 8; i++) {
		bool down = (mod >> i) & 1;
		bool was_down = (s_prev_mod >> i) & 1;
		if (down != was_down) SDLPAL_PushKey((uint16_t)(0xE0 + i), down);
	}

	for (i = 0; i < HID_KEYBOARD_KEY_MAX; i++) {
		uint8_t old_key = s_prev_keys[i];
		uint8_t new_key = report->key[i];

		if (old_key > HID_KEY_ERROR_UNDEFINED && !key_found(report->key, old_key)) {
			SDLPAL_PushKey(old_key, false);
		}
		if (new_key > HID_KEY_ERROR_UNDEFINED && !key_found(s_prev_keys, new_key)) {
			SDLPAL_PushKey(new_key, true);
		}
	}

	s_prev_mod = mod;
	memcpy(s_prev_keys, report->key, HID_KEYBOARD_KEY_MAX);
}

static void hid_iface_cb(hid_host_device_handle_t dev, const hid_host_interface_event_t event, void *arg)
{
	uint8_t data[64];
	size_t len = 0;
	hid_host_dev_params_t params;

	(void)arg;
	if (hid_host_device_get_params(dev, &params) != ESP_OK) return;

	switch (event) {
	case HID_HOST_INTERFACE_EVENT_INPUT_REPORT:
		if (hid_host_device_get_raw_input_report_data(dev, data, sizeof(data), &len) == ESP_OK &&
		    params.sub_class == HID_SUBCLASS_BOOT_INTERFACE &&
		    params.proto == HID_PROTOCOL_KEYBOARD) {
			keyboard_report(data, (int)len);
		}
		break;
	case HID_HOST_INTERFACE_EVENT_DISCONNECTED:
		ESP_LOGI(TAG, "keyboard disconnected (addr %u)", params.addr);
		release_all_keys();
		hid_host_device_close(dev);
		break;
	case HID_HOST_INTERFACE_EVENT_TRANSFER_ERROR:
		ESP_LOGW(TAG, "transfer error (addr %u)", params.addr);
		break;
	default:
		break;
	}
}

static void hid_device_connected(hid_host_device_handle_t dev)
{
	const hid_host_device_config_t dev_cfg = {
		.callback = hid_iface_cb,
		.callback_arg = NULL,
	};
	hid_host_dev_params_t params;
	hid_host_dev_info_t info;
	esp_err_t err;

	if (hid_host_device_get_params(dev, &params) != ESP_OK) return;
	if (hid_host_get_device_info(dev, &info) != ESP_OK) memset(&info, 0, sizeof(info));

	if (params.proto != HID_PROTOCOL_KEYBOARD || params.sub_class != HID_SUBCLASS_BOOT_INTERFACE) {
		ESP_LOGI(TAG, "ignoring HID interface %u of %04x:%04x (proto %d)",
		         params.iface_num, info.VID, info.PID, params.proto);
		return;
	}

	err = hid_host_device_open(dev, &dev_cfg);
	if (err == ESP_OK) err = hid_class_request_set_protocol(dev, HID_REPORT_PROTOCOL_BOOT);
	if (err == ESP_OK) err = hid_class_request_set_idle(dev, 0, 0);
	if (err == ESP_OK) err = hid_host_device_start(dev);
	if (err != ESP_OK) {
		ESP_LOGW(TAG, "keyboard %04x:%04x setup failed: %s", info.VID, info.PID, esp_err_to_name(err));
		hid_host_device_close(dev);
		return;
	}
	ESP_LOGI(TAG, "keyboard %04x:%04x ready (addr %u, iface %u)",
	         info.VID, info.PID, params.addr, params.iface_num);
}

/* Called from the HID driver's task: hand over to usb_event_task, which may block */
static void hid_driver_cb(hid_host_device_handle_t dev, const hid_host_driver_event_t event, void *arg)
{
	usb_app_event_t evt = { .handle = dev, .event = event };

	(void)arg;
	xQueueSend(s_app_events, &evt, 0);
}

static void usb_lib_task(void *arg)
{
	const usb_host_config_t host_cfg = {
		.skip_phy_setup = false,
		.intr_flags = ESP_INTR_FLAG_LEVEL1,
	};

	ESP_ERROR_CHECK(usb_host_install(&host_cfg));
	xTaskNotifyGive((TaskHandle_t)arg);

	for (;;) {
		uint32_t flags = 0;
		usb_host_lib_handle_events(portMAX_DELAY, &flags);
	}
}

static void usb_event_task(void *arg)
{
	usb_app_event_t evt;

	(void)arg;
	for (;;) {
		if (xQueueReceive(s_app_events, &evt, portMAX_DELAY) == pdTRUE &&
		    evt.event == HID_HOST_DRIVER_EVENT_CONNECTED) {
			hid_device_connected(evt.handle);
		}
	}
}

bool usb_keyboard_init(void)
{
	const hid_host_driver_config_t hid_cfg = {
		.create_background_task = true,
		.task_priority = 5,
		.stack_size = 4096,
		.core_id = 0,
		.callback = hid_driver_cb,
		.callback_arg = NULL,
	};
	esp_err_t err;

	if (s_started) return true;

	s_app_events = xQueueCreate(8, sizeof(usb_app_event_t));
	if (s_app_events == NULL) return false;

	if (xTaskCreatePinnedToCore(usb_lib_task, "usb_lib", 4096, xTaskGetCurrentTaskHandle(), 2, NULL, 0) != pdPASS) {
		ESP_LOGE(TAG, "failed to start USB host task");
		return false;
	}
	if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(2000)) == 0) {
		ESP_LOGE(TAG, "USB host did not start");
		return false;
	}

	err = hid_host_install(&hid_cfg);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "HID host install failed: %s", esp_err_to_name(err));
		return false;
	}

	if (xTaskCreatePinnedToCore(usb_event_task, "usb_hid", 4096, NULL, 2, NULL, 0) != pdPASS) {
		ESP_LOGE(TAG, "failed to start HID event task");
		return false;
	}

	s_started = true;
	ESP_LOGI(TAG, "USB host ready; plug in a keyboard");
	return true;
}
