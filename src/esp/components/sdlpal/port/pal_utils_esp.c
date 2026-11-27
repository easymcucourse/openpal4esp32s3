/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/**
 * @file pal_utils_esp.c
 * SDLPAL platform utilities for ESP32-S3 (PAL_HAS_PLATFORM_SPECIFIC_UTILS),
 * the counterpart of 3ds/pal_utils.c or unix/unix.cpp upstream.
 */

#include "esp_log.h"

#include "main.h"

static const char *TAG = "sdlpal";

static void UTIL_LogToEsp(LOGLEVEL level, const char *full_log, const char *user_log)
{
	/*
	 * full_log is "YYYY-MM-DD hh:mm:ss LEVEL: message\n". user_log is meant to
	 * be the message alone, but upstream passes a fixed offset that only
	 * matches when a log prelude is set, so skip the prefix here instead.
	 */
	const char *msg = (strlen(full_log) > 19) ? strstr(full_log + 19, ": ") : NULL;
	int len;

	(void)user_log;
	msg = msg ? msg + 2 : full_log;
	len = (int)strcspn(msg, "\n");

	if (level >= LOGLEVEL_ERROR) {
		ESP_LOGE(TAG, "%.*s", len, msg);
	} else if (level >= LOGLEVEL_WARNING) {
		ESP_LOGW(TAG, "%.*s", len, msg);
	} else {
		ESP_LOGI(TAG, "%.*s", len, msg);
	}
}

BOOL
UTIL_GetScreenSize(
	DWORD *pdwScreenWidth,
	DWORD *pdwScreenHeight
)
{
	(void)pdwScreenWidth;
	(void)pdwScreenHeight;
	return FALSE;
}

BOOL
UTIL_IsAbsolutePath(
	LPCSTR lpszFileName
)
{
	return lpszFileName != NULL && lpszFileName[0] == '/';
}

INT
UTIL_Platform_Init(
	int   argc,
	char *argv[]
)
{
	(void)argc;
	(void)argv;

	/* Messages at or above LogLevel in sdlpal.cfg go to the serial console */
	UTIL_LogAddOutputCallback(UTIL_LogToEsp, LOGLEVEL_MIN);

	gConfig.fLaunchSetting = FALSE;
	return 0;
}

VOID
UTIL_Platform_Quit(
	VOID
)
{
}
