#ifndef HL2140_USB_H
#define HL2140_USB_H

#include <stddef.h>
#include <stdint.h>
#include "hl2140_status.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hl2140_device hl2140_device_t;

/**
 * Discovers and opens the Brother HL-2140 USB device.
 * Detaches usblp kernel driver if active and claims interface 0.
 * Returns 0 on success, negative error code on failure.
 */
int hl2140_usb_open(hl2140_device_t **out_dev);

/**
 * Closes the USB device and releases claimed interfaces.
 */
void hl2140_usb_close(hl2140_device_t *dev);

/**
 * Reads the IEEE-1284 Device ID via USB Class control request.
 */
int hl2140_usb_get_device_id(hl2140_device_t *dev, char *out_buf, size_t buf_size);

/**
 * Sends a block of data to the printer via Bulk OUT endpoint.
 */
int hl2140_usb_write(hl2140_device_t *dev, const uint8_t *data, size_t len, int timeout_ms);

/**
 * Reads data from the printer via Bulk IN endpoint.
 */
int hl2140_usb_read(hl2140_device_t *dev, uint8_t *data, size_t len, int timeout_ms);

/**
 * Queries the printer condition via PJL status query over USB.
 */
int hl2140_usb_query_status(hl2140_device_t *dev, hl2140_status_info_t *out_status);

#ifdef __cplusplus
}
#endif

#endif /* HL2140_USB_H */
