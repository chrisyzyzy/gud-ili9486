/* Text is rendered one scanline at a time and streamed to the panel, so no frame buffer is needed. */
#include <stdint.h>
#include <string.h>
#include "ui.h"
#include "board.h"
#include "lcd.h"
#include "font8x16.h"

#define COLS    (BOARD_LCD_W / 8)       /* 60 */
#define ROWS    (BOARD_LCD_H / 16)      /* 20 */
#define FG      0xC618                  /* DOS light grey */
#define BG      0x0000

void ui_show_no_signal(bool usb_ok)
{
    const char *text[ROWS] = {
        "ESP32-S3 USB DISPLAY  480x320",
        "",
        "C:\\>VIDEO /CONNECT",
        "No signal found.",
        "",
        "Troubleshooting steps:",
        " 1. Use the S3 port marked USB, not UART. Data cable!",
        " 2. On the Pi run: lsusb   (look for 1d50:614d)",
        " 3. Load the driver: sudo modprobe gud",
        " 4. Check for errors: sudo dmesg | grep -i gud",
        " 5. Desktop not on this screen? Run: xrandr --auto",
        " 6. Still nothing? Replug USB or press RST",
        "",
        usb_ok ? "USB link: OK. Waiting for a picture, try step 3."
               : "USB link: not detected. Start at step 1.",
        "",
        "C:\\>_",
    };
    static uint16_t line[BOARD_LCD_W];  /* guarded by the panel lock */

    lcd_stream_begin(0, 0, BOARD_LCD_W, BOARD_LCD_H);
    for (int y = 0; y < BOARD_LCD_H; y++) {
        const char *s = text[y / 16] ? text[y / 16] : "";
        size_t len = strlen(s);
        for (int col = 0; col < COLS; col++) {
            unsigned char c = (size_t) col < len ? (unsigned char) s[col] : ' ';
            uint8_t bits = (c >= 32 && c <= 126) ? font8x16[c - 32][y % 16] : 0;
            for (int i = 0; i < 8; i++)
                line[col * 8 + i] = (bits & (0x80 >> i)) ? FG : BG;
        }
        lcd_stream_write(line, sizeof(line));
    }
    lcd_stream_end();
}
