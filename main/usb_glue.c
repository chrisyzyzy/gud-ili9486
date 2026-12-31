/* USB device on the ESP32-S3 native port (Full-Speed): one GUD vendor interface, EP OUT 0x02 */
#include <string.h>
#include "usb_glue.h"
#include "gud_driver.h"
#include "screen.h"

#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_task_wdt.h"
#include "esp_private/usb_phy.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tusb.h"

static const char *TAG = "usb";

#define USB_VID   0x1d50   /* GUD vendor/product id expected by the Linux gud driver */
#define USB_PID   0x614d

/* ------------------------------ descriptors ------------------------------ */

static const tusb_desc_device_t s_device_desc = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = TUSB_DESC_DEVICE,
    .bcdUSB             = 0x0200,
    .bDeviceClass       = 0,     /* per-interface classes */
    .bDeviceSubClass    = 0,
    .bDeviceProtocol    = 0,
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor           = USB_VID,
    .idProduct          = USB_PID,
    .bcdDevice          = 0x0100,
    .iManufacturer      = 1,
    .iProduct           = 2,
    .iSerialNumber      = 3,
    .bNumConfigurations = 1,
};

#define ITF_GUD        GUD_ITF_NUM
#define EPNUM_GUD_OUT  0x02

#define CONFIG_TOTAL_LEN  (TUD_CONFIG_DESC_LEN + 9 + 7)

static const uint8_t s_config_desc[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, CONFIG_TOTAL_LEN, 0x80 /* bus powered */, 500),
    /* GUD: vendor class interface with one bulk OUT endpoint */
    9, TUSB_DESC_INTERFACE, ITF_GUD, 0, 1, TUSB_CLASS_VENDOR_SPECIFIC, 0x00, 0x00, 0,
    7, TUSB_DESC_ENDPOINT, EPNUM_GUD_OUT, TUSB_XFER_BULK, U16_TO_U8S_LE(64), 0,
};

uint8_t const *tud_descriptor_device_cb(void) { return (uint8_t const *) &s_device_desc; }
uint8_t const *tud_descriptor_configuration_cb(uint8_t index) { (void) index; return s_config_desc; }

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    static uint16_t desc[33];
    char serial[13];
    const char *str;
    (void) langid;

    switch (index) {
    case 0:
        desc[1] = 0x0409;
        desc[0] = (uint16_t) ((TUSB_DESC_STRING << 8) | 4);
        return desc;
    case 1: str = "ESP32-S3"; break;
    case 2: str = "ILI9486 GUD Display"; break;
    case 3: {
        uint8_t mac[6];
        esp_efuse_mac_get_default(mac);
        snprintf(serial, sizeof(serial), "%02X%02X%02X%02X%02X%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        str = serial;
        break;
    }
    default:
        return NULL;
    }

    size_t len = strlen(str);
    if (len > 31) len = 31;
    for (size_t i = 0; i < len; i++)
        desc[1 + i] = (uint16_t) str[i];
    desc[0] = (uint16_t) ((TUSB_DESC_STRING << 8) | (2 * len + 2));
    return desc;
}

void tud_mount_cb(void)
{
    screen_usb(true);
}

/* Host deconfigured the device */
void tud_umount_cb(void)
{
    gud_driver_discard();
    screen_usb(false);
}

/* ------------------------------ stack bring-up ------------------------------ */

static void usb_task(void *arg)
{
    (void) arg;

    usb_phy_config_t phy_conf = {
        .controller = USB_PHY_CTRL_OTG,
        .target = USB_PHY_TARGET_INT,
        .otg_mode = USB_OTG_MODE_DEVICE,
        .otg_speed = USB_PHY_SPEED_FULL,
    };
    usb_phy_handle_t phy;
    ESP_ERROR_CHECK(usb_new_phy(&phy_conf, &phy));

    tusb_rhport_init_t init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_FULL,
    };
    if (!tusb_rhport_init(0, &init)) {
        ESP_LOGE(TAG, "tusb_rhport_init failed");
        vTaskDelete(NULL);
    }
    ESP_LOGI(TAG, "TinyUSB device started");

    /* Watched by the task WDT (panics -> reboot), so a hung USB stack
     * cannot stay stuck */
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    for (;;) {
        tud_task_ext(100, false);
        esp_task_wdt_reset();
    }
}

void usb_glue_start(void)
{
    xTaskCreatePinnedToCore(usb_task, "usb", 6144, NULL, 5, NULL, 1);
}

/* ------------------------------ reboot request ----------------------------- */

static void reboot_cb(void *arg)
{
    (void) arg;
    esp_restart();      
}

void usb_glue_reboot(void)
{
    static esp_timer_handle_t s_timer;
    const esp_timer_create_args_t args = { .callback = reboot_cb, .name = "reboot" };

    ESP_LOGW(TAG, "reboot requested over USB");
    tud_disconnect();   /* drop D+ now so the host sees the device go away before restarting */
    if (!s_timer && esp_timer_create(&args, &s_timer) != ESP_OK)
        esp_restart();
    esp_timer_start_once(s_timer, 300 * 1000);
}
