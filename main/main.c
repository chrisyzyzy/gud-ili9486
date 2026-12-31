/*
 * GUD (Generic USB Display) firmware: ESP32-S3 + 3.5" ILI9486 parallel shield.
 * Port of gud-es3c28p by Nhat Tran (MIT). Internal SRAM only, no touch.
 */
#include <stdlib.h>
#include "esp_log.h"
#include "esp_heap_caps.h"

#include "board.h"
#include "lcd.h"
#include "usb_glue.h"
#include "screen.h"
#include "gud.h"
#include "gud_driver.h"
#include "gud_lz4.h"

static const char *TAG = "main";

/* Largest piece the host sends at once (it splits bigger updates into bands). Two of these, the 64 KB
 * LZ4 window and the LCD bounce buffers all live in internal SRAM. */
#define GUD_BUF_BYTES (32 * 1024)

static const uint8_t s_formats[] = { GUD_PIXEL_FORMAT_RGB565 };

static struct gud_display_timings s_timings = {
    .hfront = 8, .hsync = 4, .hback = 8,
    .vfront = 8, .vsync = 4, .vback = 8,
    .framerate = 60,
};

static struct gud_display_edid s_edid = {
    .name = "ILI9486 GUD",
    .pnp = "GUD",
    .product_code = 1,
    .week = 1,
    .year = 2026,
    .width_mm = BOARD_LCD_W_MM,
    .height_mm = BOARD_LCD_H_MM,
    .bit_depth = 8,
    .gamma = 220,
    .chromaticity = NULL,
    .timings = &s_timings,
    .get_serial_number = NULL,
};

static int controller_enable(const struct gud_display *disp, uint8_t enable)
{
    if (!enable) {
        gud_driver_discard();
        screen_signal_lost();
    }
    return 0;
}

/* DPMS is ignored: the backlight can't be switched off, and the picture stays valid for wake-up */
static int display_enable(const struct gud_display *disp, uint8_t enable) { return 0; }

static int state_commit(const struct gud_display *disp, const struct gud_state_req *state, uint8_t num) { return 0; }

static int set_buffer(const struct gud_display *disp, const struct gud_set_buffer_req *req)
{
    screen_picture();
    return 0;
}

static void rect_begin(const struct gud_display *disp, const struct gud_set_buffer_req *req)
{
    lcd_stream_begin(req->x, req->y, req->width, req->height);
}

static void rect_write(const struct gud_display *disp, const void *pixels, size_t len)
{
    lcd_stream_write(pixels, len);
}

static void rect_end(const struct gud_display *disp) { lcd_stream_end(); }

static struct gud_display s_display = {
    .width = BOARD_LCD_W,
    .height = BOARD_LCD_H,
    .flags = 0,
    .compression = GUD_COMPRESSION_LZ4,
    .max_buffer_size = GUD_BUF_BYTES,
    .formats = s_formats,
    .num_formats = sizeof(s_formats),
    .edid = &s_edid,
    .controller_enable = controller_enable,
    .display_enable = display_enable,
    .set_buffer = set_buffer,
    .rect_begin = rect_begin,
    .rect_write = rect_write,
    .rect_end = rect_end,
    .state_commit = state_commit,
};

void app_main(void)
{
    ESP_ERROR_CHECK(lcd_init());
    screen_init();

    void *rx[GUD_RX_BUFS];
    for (int i = 0; i < GUD_RX_BUFS; i++)
        rx[i] = heap_caps_malloc(GUD_BUF_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    void *window = heap_caps_malloc(GUD_LZ4_WINDOW_SIZE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!rx[0] || !rx[1] || !window) {
        ESP_LOGE(TAG, "out of memory for GUD buffers");
        abort();
    }
    ESP_ERROR_CHECK(gud_driver_setup(&s_display, rx, GUD_BUF_BYTES, window, 0));

    usb_glue_start();
    ESP_LOGI(TAG, "ready; free internal %u", (unsigned) heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}
