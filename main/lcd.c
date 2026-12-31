/*
 * ILI9486 on an 8-bit 8080 bus, driven by the ESP32-S3 LCD peripheral with DMA from internal SRAM.
 *
 * Pixels are byte-swapped into one of two bounce buffers. Unlike SPI panel IO, the i80 driver does not
 * make a new colour transfer wait for the previous one, so a counting semaphore (given by the transfer-done
 * callback) says when a buffer may be filled again.
 */
#include <stdbool.h>
#include <stdint.h>
#include "lcd.h"
#include "board.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_io_i80.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "lcd";

#define BOUNCE_PX       (BOARD_LCD_W * 10)
#define BOUNCE_BYTES    (BOUNCE_PX * 2)

#define CMD_SWRESET     0x01
#define CMD_SLPOUT      0x11
#define CMD_INVOFF      0x20
#define CMD_INVON       0x21
#define CMD_DISPON      0x29
#define CMD_CASET       0x2A
#define CMD_RASET       0x2B
#define CMD_RAMWR       0x2C
#define CMD_MADCTL      0x36
#define CMD_COLMOD      0x3A
#define CMD_RAMWRC      0x3C

static esp_lcd_panel_io_handle_t s_io;
static SemaphoreHandle_t s_lock;
static SemaphoreHandle_t s_free;    /* bounce buffers not on the wire */

static uint16_t *s_bounce[2];
static int s_cur;
static size_t s_fill;
static bool s_have;                 /* s_bounce[s_cur] is ours to fill */
static bool s_first;

typedef struct { uint8_t cmd, len, data[15]; } ili_cmd_t;

static const ili_cmd_t s_init_cmds[] = {
    { CMD_COLMOD, 1, { 0x55 } },
    { 0xC2, 1,  { 0x44 } },
    { 0xC5, 4,  { 0x00, 0x00, 0x00, 0x00 } },
    { 0xE0, 15, { 0x0F, 0x1F, 0x1C, 0x0C, 0x0F, 0x08, 0x48, 0x98, 0x37, 0x0A, 0x13, 0x04, 0x11, 0x0D, 0x00 } },
    { 0xE1, 15, { 0x0F, 0x32, 0x2E, 0x0B, 0x0D, 0x05, 0x47, 0x75, 0x37, 0x06, 0x10, 0x03, 0x24, 0x20, 0x00 } },
};

static esp_err_t tx(uint8_t cmd, const void *data, size_t len)
{
    return esp_lcd_panel_io_tx_param(s_io, cmd, data, len);
}

static bool IRAM_ATTR trans_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *ev, void *ctx)
{
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_free, &woken);
    return woken == pdTRUE;
}

esp_err_t lcd_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    s_free = xSemaphoreCreateCounting(2, 2);
    for (int i = 0; i < 2; i++)
        s_bounce[i] = heap_caps_malloc(BOUNCE_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    ESP_RETURN_ON_FALSE(s_lock && s_free && s_bounce[0] && s_bounce[1], ESP_ERR_NO_MEM, TAG, "out of memory");

    gpio_set_direction(BOARD_LCD_RD, GPIO_MODE_OUTPUT);
    gpio_set_level(BOARD_LCD_RD, 1);
    gpio_set_direction(BOARD_LCD_RST, GPIO_MODE_OUTPUT);
    gpio_set_level(BOARD_LCD_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(BOARD_LCD_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(120));

    const esp_lcd_i80_bus_config_t bus_cfg = {
        .dc_gpio_num = BOARD_LCD_RS,
        .wr_gpio_num = BOARD_LCD_WR,
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .data_gpio_nums = BOARD_LCD_DATA_PINS,
        .bus_width = 8,
        .max_transfer_bytes = BOUNCE_BYTES,
    };
    esp_lcd_i80_bus_handle_t bus;
    ESP_RETURN_ON_ERROR(esp_lcd_new_i80_bus(&bus_cfg, &bus), TAG, "i80 bus");

    const esp_lcd_panel_io_i80_config_t io_cfg = {
        .cs_gpio_num = BOARD_LCD_CS,
        .pclk_hz = BOARD_LCD_PCLK_HZ,
        .trans_queue_depth = 4,
        .on_color_trans_done = trans_done,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .dc_levels = { .dc_idle_level = 0, .dc_cmd_level = 0, .dc_dummy_level = 0, .dc_data_level = 1 },
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i80(bus, &io_cfg, &s_io), TAG, "panel IO");

    ESP_RETURN_ON_ERROR(tx(CMD_SWRESET, NULL, 0), TAG, "reset");
    vTaskDelay(pdMS_TO_TICKS(120));
    ESP_RETURN_ON_ERROR(tx(CMD_SLPOUT, NULL, 0), TAG, "sleep out");
    vTaskDelay(pdMS_TO_TICKS(120));
    for (size_t i = 0; i < sizeof(s_init_cmds) / sizeof(s_init_cmds[0]); i++)
        ESP_RETURN_ON_ERROR(tx(s_init_cmds[i].cmd, s_init_cmds[i].data, s_init_cmds[i].len), TAG, "init");

    /* MV = landscape; MX | MY turns it upside down */
    const uint8_t madctl = (BOARD_LCD_ROTATION == 1 ? 0x20 : 0xE0) | (BOARD_LCD_BGR ? 0x08 : 0);
    tx(CMD_MADCTL, &madctl, 1);
    tx(BOARD_LCD_INVERT ? CMD_INVON : CMD_INVOFF, NULL, 0);
    tx(CMD_DISPON, NULL, 0);

    ESP_LOGI(TAG, "ILI9486 %ux%u, 8-bit bus at %d MHz", BOARD_LCD_W, BOARD_LCD_H, BOARD_LCD_PCLK_HZ / 1000000);
    return ESP_OK;
}

static void stream_send(void)
{
    if (!s_fill)
        return;
    ESP_ERROR_CHECK(esp_lcd_panel_io_tx_color(s_io, s_first ? CMD_RAMWR : CMD_RAMWRC,
                                              s_bounce[s_cur], s_fill * 2));
    s_first = false;
    s_have = false;
    s_cur ^= 1;
    s_fill = 0;
}

/* Copy n pixels, swapping the bytes of each one (little endian host -> big endian panel) */
static void swap_copy(uint16_t *dst, const uint16_t *src, size_t n)
{
    if (n && (((uintptr_t) dst ^ (uintptr_t) src) & 2) == 0) {
        if ((uintptr_t) dst & 2) {
            *dst++ = __builtin_bswap16(*src++);
            n--;
        }
        uint32_t *d = (uint32_t *) dst;
        const uint32_t *s = (const uint32_t *) src;
        for (; n >= 8; n -= 8, d += 4, s += 4) {
            uint32_t a = s[0], b = s[1], c = s[2], e = s[3];
            d[0] = ((a & 0x00FF00FF) << 8) | ((a >> 8) & 0x00FF00FF);
            d[1] = ((b & 0x00FF00FF) << 8) | ((b >> 8) & 0x00FF00FF);
            d[2] = ((c & 0x00FF00FF) << 8) | ((c >> 8) & 0x00FF00FF);
            d[3] = ((e & 0x00FF00FF) << 8) | ((e >> 8) & 0x00FF00FF);
        }
        for (; n >= 2; n -= 2, d++, s++) {
            uint32_t a = *s;
            *d = ((a & 0x00FF00FF) << 8) | ((a >> 8) & 0x00FF00FF);
        }
        dst = (uint16_t *) d;
        src = (const uint16_t *) s;
    }
    while (n--)
        *dst++ = __builtin_bswap16(*src++);
}

void lcd_stream_begin(unsigned x, unsigned y, unsigned w, unsigned h)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);

    unsigned x1 = x + w - 1, y1 = y + h - 1;
    uint8_t c[4] = { x >> 8, x, x1 >> 8, x1 };
    uint8_t r[4] = { y >> 8, y, y1 >> 8, y1 };
    tx(CMD_CASET, c, 4);
    tx(CMD_RASET, r, 4);
    s_first = true;
    s_fill = 0;
}

void lcd_stream_write(const void *pixels, size_t bytes)
{
    const uint16_t *p = pixels;
    size_t n = bytes / 2;

    while (n) {
        if (!s_have) {
            xSemaphoreTake(s_free, portMAX_DELAY);
            s_have = true;
        }
        size_t c = BOUNCE_PX - s_fill;
        if (c > n)
            c = n;
        swap_copy(s_bounce[s_cur] + s_fill, p, c);
        s_fill += c;
        p += c;
        n -= c;
        if (s_fill == BOUNCE_PX)
            stream_send();
    }
}

void lcd_stream_end(void)
{
    stream_send();
    xSemaphoreGive(s_lock);
}
