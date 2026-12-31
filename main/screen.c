/* The shield's backlight has no control pin, so the "No signal" screen simply stays up until there is a
 * picture. Called from app_main and the USB task, hence the mutex. */
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "screen.h"
#include "ui.h"

static SemaphoreHandle_t s_lock;
static bool s_usb;
static bool s_picture;

static void update(bool usb, bool picture)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_usb = usb;
    s_picture = picture;
    if (!s_picture)
        ui_show_no_signal(s_usb);
    xSemaphoreGive(s_lock);
}

void screen_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    update(false, false);
}

void screen_picture(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_picture = true;
    xSemaphoreGive(s_lock);
}

void screen_usb(bool connected) { update(connected, false); }

void screen_signal_lost(void) { update(s_usb, false); }
