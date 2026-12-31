#pragma once
/* Start the TinyUSB device stack (task pinned to core 1). */
void usb_glue_start(void);

/* Vendor request (bmRequestType 0x40, wValue/wIndex 0, no data) (restart the firmware) */
#define USB_REQ_VENDOR_REBOOT  0xB0
/* Vendor request (bmRequestType 0xC0) returning struct gud_driver_stats, used by tools/gud_bench.c */
#define USB_REQ_VENDOR_STATS   0xB1

/* Restart shortly (after the current control transfer has been acknowledged). */
void usb_glue_reboot(void);
