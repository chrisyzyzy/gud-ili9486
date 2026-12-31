#pragma once
#include <stddef.h>
#include "esp_err.h"

esp_err_t lcd_init(void);

/* Streaming writes: open a rectangle, feed little-endian RGB565 pixels (any number of calls, even byte
 * counts), close it. begin..end holds the panel lock. No frame buffer: the panel's own memory is the only one. */
void lcd_stream_begin(unsigned x, unsigned y, unsigned w, unsigned h);
void lcd_stream_write(const void *pixels, size_t bytes);
void lcd_stream_end(void);
