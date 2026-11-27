/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/** @file lcd_ili9341.h ILI9341 LCD driver (provides SDLPAL_Port_DrawRect / Present). */

#ifndef LCD_ILI9341_H
#define LCD_ILI9341_H

#include <stdbool.h>

/** Bring up the SPI bus and the panel, and clear it to black. Call before the engine starts. */
bool lcd_init(void);

/** Clear the whole panel to black. */
void lcd_clear(void);

#endif /* LCD_ILI9341_H */
