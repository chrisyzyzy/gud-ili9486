#pragma once

/* 3.5" 8-bit parallel "TFT LCD Shield" (ILI9486, 320x480) on an ESP32-S3.
 * Shield 5V and GND to the board; leave the shield's 3V3 pin and the SD pins unconnected. */
#define BOARD_LCD_DATA_PINS  { 4, 5, 6, 7, 8, 9, 10, 11 }   /* LCD_D0..LCD_D7 */
#define BOARD_LCD_WR         12
#define BOARD_LCD_RS         13
#define BOARD_LCD_CS         14
#define BOARD_LCD_RST        15
#define BOARD_LCD_RD         16      /* held high, the panel is never read */

#ifndef BOARD_LCD_PCLK_HZ
#define BOARD_LCD_PCLK_HZ    (10 * 1000 * 1000)
#endif

/* 1 = landscape, 3 = landscape upside down */
#ifndef BOARD_LCD_ROTATION
#define BOARD_LCD_ROTATION   1
#endif
#if BOARD_LCD_ROTATION != 1 && BOARD_LCD_ROTATION != 3
#error "The text screen is laid out for landscape: use rotation 1 or 3"
#endif

#define BOARD_LCD_W          480
#define BOARD_LCD_H          320
#define BOARD_LCD_W_MM       73
#define BOARD_LCD_H_MM       49

/* If red and blue are swapped flip BGR; if the picture looks like a negative flip INVERT */
#define BOARD_LCD_BGR        1
#define BOARD_LCD_INVERT     0
