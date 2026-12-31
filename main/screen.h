#pragma once
#include <stdbool.h>

/* Show the "No signal" screen. Call after lcd_init(). */
void screen_init(void);
/* The host is sending a picture. */
void screen_picture(void);
/* The host configured (true) or dropped (false) the USB device. */
void screen_usb(bool connected);
/* The host stopped driving the display. */
void screen_signal_lost(void);
