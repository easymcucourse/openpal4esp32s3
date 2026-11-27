/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Copyright (C) 2026 openpal4esp32s3 contributors
 *
 * Panel bring-up adapted from tiny386hen esp/main/lcd_ili9341.c
 * (Copyright (c) 2024-2025, Chunhui He, BSD-3-Clause; see
 * copyright/TINY386HEN-LICENSE.txt).
 */

/**
 * @file lcd_ili9341.c
 * ILI9341 SPI LCD driver: implements SDLPAL_Port_DrawRect / SDLPAL_Port_Present.
 *
 * The engine's 320x200 8bpp picture is shown centered on the 320x240 panel
 * (20-pixel black bars). Each rectangle is converted to byte-swapped RGB565
 * in bands of BAND_LINES rows, in two DMA buffers in internal RAM, so the CPU
 * converts one band while SPI DMA sends the other.
 *
 * Buffer ownership is tracked with a counting semaphore: one token per free
 * buffer, taken before a buffer is filled and given back from the SPI
 * "color transfer done" callback. Transfers finish in order and buffers are
 * used round-robin, so a token always means the oldest buffer is free.
 */

#include <stdbool.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_ili9341.h"
#include "esp_log.h"

#include "sdlpal_port.h"
#include "lcd_ili9341.h"

static const char *TAG = "lcd";

#define GAME_W      SDLPAL_SCREEN_WIDTH
#define GAME_H      SDLPAL_SCREEN_HEIGHT
#define GAME_Y0     ((LCD_HEIGHT - GAME_H) / 2)   /* top black bar */
#define BAND_LINES  20
#define NUM_BUFS    2

static esp_lcd_panel_handle_t s_panel;
static SemaphoreHandle_t s_free_bufs;
static uint16_t *s_bufs[NUM_BUFS];
static int s_next_buf;

/* Palette copy in internal RAM: the engine's lives in PSRAM */
static uint16_t s_pal[256];

static bool lcd_color_trans_done(esp_lcd_panel_io_handle_t panel_io,
                                 esp_lcd_panel_io_event_data_t *edata, void *user_ctx)
{
	BaseType_t woken = pdFALSE;

	(void)panel_io;
	(void)edata;
	(void)user_ctx;
	xSemaphoreGiveFromISR(s_free_bufs, &woken);
	return woken == pdTRUE;
}

static uint16_t *lcd_get_buf(void)
{
	uint16_t *buf;

	xSemaphoreTake(s_free_bufs, portMAX_DELAY);
	buf = s_bufs[s_next_buf];
	s_next_buf = (s_next_buf + 1) % NUM_BUFS;
	return buf;
}

/* Queue a w*h RGB565 block at panel coordinates (x, y); buf came from lcd_get_buf() */
static void lcd_send(uint16_t *buf, int x, int y, int w, int h)
{
	esp_err_t err = esp_lcd_panel_draw_bitmap(s_panel, x, y, x + w, y + h, buf);

	if (err != ESP_OK) {
		/* Nothing was queued, so no callback will free the buffer */
		ESP_LOGE(TAG, "draw_bitmap failed: %s", esp_err_to_name(err));
		xSemaphoreGive(s_free_bufs);
	}
}

/* Wait until every queued transfer has finished */
static void lcd_wait_idle(void)
{
	int i;

	for (i = 0; i < NUM_BUFS; i++) xSemaphoreTake(s_free_bufs, portMAX_DELAY);
	for (i = 0; i < NUM_BUFS; i++) xSemaphoreGive(s_free_bufs);
}

static void lcd_fill_black(int y, int h)
{
	while (h > 0) {
		int rows = h > BAND_LINES ? BAND_LINES : h;
		uint16_t *buf = lcd_get_buf();

		memset(buf, 0, (size_t)LCD_WIDTH * rows * sizeof(uint16_t));
		lcd_send(buf, 0, y, LCD_WIDTH, rows);
		y += rows;
		h -= rows;
	}
}

bool lcd_init(void)
{
	esp_lcd_panel_io_handle_t io = NULL;
	int i;

	ESP_LOGI(TAG, "ILI9341 %dx%d, SPI %d MHz", LCD_WIDTH, LCD_HEIGHT, LCD_SPI_CLK_HZ / 1000000);

#if LCD_SPI_BL >= 0
	{
		gpio_config_t bl = {
			.pin_bit_mask = 1ULL << LCD_SPI_BL,
			.mode = GPIO_MODE_OUTPUT,
		};
		ESP_ERROR_CHECK(gpio_config(&bl));
		gpio_set_level(LCD_SPI_BL, 1);
	}
#endif

	for (i = 0; i < NUM_BUFS; i++) {
		s_bufs[i] = heap_caps_malloc((size_t)LCD_WIDTH * BAND_LINES * sizeof(uint16_t),
		                             MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
		if (s_bufs[i] == NULL) {
			ESP_LOGE(TAG, "no internal DMA memory for band buffers");
			return false;
		}
	}
	s_free_bufs = xSemaphoreCreateCounting(NUM_BUFS, NUM_BUFS);
	if (s_free_bufs == NULL) return false;

	spi_bus_config_t bus = {
		.sclk_io_num = LCD_SPI_SCLK,
		.mosi_io_num = LCD_SPI_MOSI,
		.miso_io_num = LCD_SPI_MISO,
		.quadwp_io_num = -1,
		.quadhd_io_num = -1,
		.max_transfer_sz = LCD_WIDTH * BAND_LINES * sizeof(uint16_t),
	};
	ESP_ERROR_CHECK(spi_bus_initialize(LCD_SPI_HOST, &bus, SPI_DMA_CH_AUTO));

	esp_lcd_panel_io_spi_config_t io_cfg = {
		.dc_gpio_num = LCD_SPI_DC,
		.cs_gpio_num = LCD_SPI_CS,
		.pclk_hz = LCD_SPI_CLK_HZ,
		.lcd_cmd_bits = 8,
		.lcd_param_bits = 8,
		.spi_mode = 0,
		.trans_queue_depth = 10,
		.on_color_trans_done = lcd_color_trans_done,
	};
	ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_HOST, &io_cfg, &io));

	esp_lcd_panel_dev_config_t panel_cfg = {
		.reset_gpio_num = LCD_SPI_RST,
		.rgb_ele_order = LCD_RGB_ORDER_BGR ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB,
		.bits_per_pixel = 16,
	};
	ESP_ERROR_CHECK(esp_lcd_new_panel_ili9341(io, &panel_cfg, &s_panel));
	ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
	ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
	ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(s_panel, LCD_SWAP_XY));
	ESP_ERROR_CHECK(esp_lcd_panel_mirror(s_panel, LCD_MIRROR_X, LCD_MIRROR_Y));
	ESP_ERROR_CHECK(esp_lcd_panel_invert_color(s_panel, LCD_INVERT_COLOR));

	lcd_fill_black(0, LCD_HEIGHT);
	lcd_wait_idle();
	ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));
	return true;
}

void lcd_clear(void)
{
	if (s_panel == NULL) return;
	lcd_fill_black(0, LCD_HEIGHT);
	lcd_wait_idle();
}

void SDLPAL_Port_DrawRect(const uint8_t *src, int pitch, int x, int y, int w, int h, const uint16_t *pal565)
{
	if (s_panel == NULL || w <= 0 || h <= 0) return;

	memcpy(s_pal, pal565, sizeof(s_pal));

	/* Bands of up to BAND_LINES rows of width w; a band buffer holds LCD_WIDTH*BAND_LINES pixels */
	while (h > 0) {
		int rows = h > BAND_LINES ? BAND_LINES : h;
		uint16_t *buf = lcd_get_buf();
		uint16_t *d = buf;
		int r, c;

		if (src == NULL) {
			memset(buf, 0, (size_t)w * rows * sizeof(uint16_t));
		} else {
			for (r = 0; r < rows; r++) {
				const uint8_t *s = src + r * pitch;
				for (c = 0; c < w; c++) {
					*d++ = s_pal[s[c]];
				}
			}
			src += rows * pitch;
		}

		lcd_send(buf, x, GAME_Y0 + y, w, rows);
		y += rows;
		h -= rows;
	}
}

void SDLPAL_Port_Present(void)
{
	/* Let the frame reach the panel before the engine moves on to timing the next one */
	if (s_panel != NULL) lcd_wait_idle();
}
