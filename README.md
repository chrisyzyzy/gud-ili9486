# gud-ili9486

USB monitor firmware for Linux and Windows built for an **ESP32-S3** paired with a **3.5" 8-bit parallel ILI9486 shield (480x320)** using the `gud` protocol. 

* **Framework:** PlatformIO / ESP-IDF
* **Memory:** Internal SRAM only (PSRAM not required)
* **Not Included:** Touch input and SD card support

## Supported Operating Systems

* **Linux:** Supported natively via the mainline `gud` kernel driver.
* **Windows:** Supported via the third-party [gud-windows-driver](https://github.com/1linux/gud-windows-driver) If you're on Windows, visit the repository and follow the setup instructions.

## Wiring

| Shield | ESP32-S3 |
|---|---|
| LCD_D0..LCD_D7 | GPIO4..GPIO11 |
| LCD_WR / LCD_RS / LCD_CS | GPIO12 / 13 / 14 |
| LCD_RST / LCD_RD | GPIO15 / 16 |
| 5V / GND | 5V / GND |

Leave 3V3 and the SD pins unconnected.

## Build and flash

    pio run -t upload
    pio device monitor

Use the board's UART/COM port for flashing and logs. Connect its native "USB" port to the Linux computer.
If the S3's 5V pin does not supply power from the port you use, feed the shield from your 5V rail.

## Linux side

    sudo modprobe gud
    lsusb                 # 1d50:614d

## Tuning (platformio.ini)

`BOARD_LCD_PCLK_HZ` (default 10 MHz), `BOARD_LCD_ROTATION` (1 or 3).
Colours swapped or negative: `BOARD_LCD_BGR` / `BOARD_LCD_INVERT` in `main/board.h`.
