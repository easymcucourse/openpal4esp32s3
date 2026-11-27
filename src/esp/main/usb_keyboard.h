/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/** @file usb_keyboard.h USB HID keyboard input for SDLPAL. */

#ifndef USB_KEYBOARD_H
#define USB_KEYBOARD_H

#include <stdbool.h>

/** Start the USB host and HID driver; keys go to SDLPAL_PushKey(). Hot-plug is supported. */
bool usb_keyboard_init(void);

#endif /* USB_KEYBOARD_H */
