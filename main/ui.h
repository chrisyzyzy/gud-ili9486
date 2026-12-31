#pragma once
#include <stdbool.h>

/* Draw the DOS-style "No signal" screen. usb_ok: the host has configured the USB device. */
void ui_show_no_signal(bool usb_ok);
