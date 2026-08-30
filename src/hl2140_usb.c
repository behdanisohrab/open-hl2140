#include "hl2140_usb.h"
#include "hl2140_protocol.h"
#include <libusb-1.0/libusb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HL2140_EP_OUT 0x01
#define HL2140_EP_IN  0x82

struct hl2140_device {
    libusb_context *ctx;
    libusb_device_handle *handle;
    int kernel_driver_detached;
};

int hl2140_usb_open(hl2140_device_t **out_dev) {
    if (!out_dev) return -1;
    *out_dev = NULL;

    hl2140_device_t *dev = (hl2140_device_t *)calloc(1, sizeof(hl2140_device_t));
    if (!dev) return -1;

    int ret = libusb_init(&dev->ctx);
    if (ret < 0) {
        free(dev);
        return ret;
    }

    dev->handle = libusb_open_device_with_vid_pid(dev->ctx, HL2140_USB_VID, HL2140_USB_PID);
    if (!dev->handle) {
        libusb_exit(dev->ctx);
        free(dev);
        return -2; /* Device not found / cannot open */
    }

    /* Detach kernel driver (usblp) if attached */
    if (libusb_kernel_driver_active(dev->handle, 0) == 1) {
        if (libusb_detach_kernel_driver(dev->handle, 0) == 0) {
            dev->kernel_driver_detached = 1;
        }
    }

    ret = libusb_claim_interface(dev->handle, 0);
    if (ret < 0) {
        libusb_close(dev->handle);
        libusb_exit(dev->ctx);
        free(dev);
        return ret;
    }

    *out_dev = dev;
    return 0;
}

void hl2140_usb_close(hl2140_device_t *dev) {
    if (!dev) return;

    if (dev->handle) {
        libusb_release_interface(dev->handle, 0);
        if (dev->kernel_driver_detached) {
            libusb_attach_kernel_driver(dev->handle, 0);
        }
        libusb_close(dev->handle);
    }

    if (dev->ctx) {
        libusb_exit(dev->ctx);
    }

    free(dev);
}

int hl2140_usb_get_device_id(hl2140_device_t *dev, char *out_buf, size_t buf_size) {
    if (!dev || !dev->handle || !out_buf || buf_size == 0) return -1;

    uint8_t raw[1024] = {0};
    /* USB Printer Class GET_DEVICE_ID request (0xA1, 0x00, wValue=0, wIndex=0) */
    int ret = libusb_control_transfer(
        dev->handle,
        0xA1, 0, 0, 0,
        (unsigned char *)raw, sizeof(raw),
        2000
    );

    if (ret < 2) return -1;

    size_t id_len = (size_t)((raw[0] << 8) | raw[1]);
    if (id_len > (size_t)(ret - 2)) {
        id_len = (size_t)(ret - 2);
    }

    if (id_len >= buf_size) {
        id_len = buf_size - 1;
    }

    memcpy(out_buf, raw + 2, id_len);
    out_buf[id_len] = '\0';
    return 0;
}

int hl2140_usb_write(hl2140_device_t *dev, const uint8_t *data, size_t len, int timeout_ms) {
    if (!dev || !dev->handle || !data) return -1;

    int transferred = 0;
    int ret = libusb_bulk_transfer(
        dev->handle,
        HL2140_EP_OUT,
        (unsigned char *)data,
        (int)len,
        &transferred,
        (unsigned int)(timeout_ms > 0 ? timeout_ms : 5000)
    );

    if (ret != 0 && ret != LIBUSB_ERROR_TIMEOUT) {
        return ret;
    }

    return transferred;
}

int hl2140_usb_read(hl2140_device_t *dev, uint8_t *data, size_t len, int timeout_ms) {
    if (!dev || !dev->handle || !data) return -1;

    int transferred = 0;
    int ret = libusb_bulk_transfer(
        dev->handle,
        HL2140_EP_IN,
        (unsigned char *)data,
        (int)len,
        &transferred,
        (unsigned int)(timeout_ms > 0 ? timeout_ms : 2000)
    );

    if (ret != 0 && ret != LIBUSB_ERROR_TIMEOUT) {
        return ret;
    }

    return transferred;
}

int hl2140_usb_query_status(hl2140_device_t *dev, hl2140_status_info_t *out_status) {
    if (!dev || !out_status) return -1;
    memset(out_status, 0, sizeof(hl2140_status_info_t));

    const char *query = "\x1b%-12345X@PJL \r\n@PJL INFO STATUS\r\n\x1b%-12345X";
    int written = hl2140_usb_write(dev, (const uint8_t *)query, strlen(query), 1000);
    if (written <= 0) return -1;

    char resp_buf[1024] = {0};
    int read_bytes = hl2140_usb_read(dev, (uint8_t *)resp_buf, sizeof(resp_buf) - 1, 2000);
    if (read_bytes <= 0) {
        /* Default to ready if no error code received */
        out_status->state = HL2140_STATE_READY;
        snprintf(out_status->display_message, sizeof(out_status->display_message), "Connected (Idle)");
        return 0;
    }

    resp_buf[read_bytes] = '\0';
    return hl2140_parse_pjl_status(resp_buf, out_status);
}
