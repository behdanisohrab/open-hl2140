#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hl2140_protocol.h"
#include "hl2140_encoder.h"
#include "hl2140_status.h"
#include "hl2140_usb.h"

static void print_usage(const char *prog) {
    printf("Brother HL-2140 Diagnostic & Printing Tool\n");
    printf("Usage:\n");
    printf("  %s --info\n", prog);
    printf("  %s --status\n", prog);
    printf("  %s --send-raw <file.prn>\n", prog);
    printf("  %s --print-test-page [--resolution 300|600|1200] [--paper A4|Letter] [--out <file.prn>]\n", prog);
}

static int generate_test_pattern(FILE *stream, hl2140_resolution_t res, hl2140_paper_size_t paper) {
    uint32_t width_dots = (res == HL2140_RES_300) ? 2400 : ((res == HL2140_RES_600) ? 4800 : 9600);
    uint32_t height_dots = (res == HL2140_RES_300) ? 3400 : ((res == HL2140_RES_600) ? 6800 : 13600);
    uint32_t bytes_per_line = (width_dots + 7) / 8;

    hl2140_job_config_t job = {
        .job_name = "HL2140_Test_Pattern",
        .resolution = res,
        .media_type = HL2140_MEDIA_REGULAR,
        .paper_size = paper,
        .econo_mode = HL2140_ECONO_OFF,
        .copies = 1
    };

    hl2140_page_config_t page = {
        .width_pixels = width_dots,
        .height_pixels = height_dots,
        .bytes_per_line = bytes_per_line,
        .resolution = res
    };

    hl2140_write_job_header(stream, &job);
    hl2140_write_page_header(stream, &job, &page);

    uint8_t *cur_line = (uint8_t *)calloc(1, bytes_per_line);
    uint8_t *ref_line = (uint8_t *)calloc(1, bytes_per_line);
    uint8_t *enc_buf = (uint8_t *)malloc(bytes_per_line + 64);
    hl2140_block_t *blk = hl2140_block_create(stream);

    for (uint32_t y = 0; y < height_dots; ++y) {
        memset(cur_line, 0, bytes_per_line);

        /* Top and bottom margin border */
        if (y < 20 || (y >= height_dots - 20)) {
            memset(cur_line, 0xFF, bytes_per_line);
        } else {
            /* Left and right vertical borders */
            cur_line[0] |= 0xF0;
            cur_line[bytes_per_line - 1] |= 0x0F;

            /* Calibration rules every 150 lines */
            if (y % 150 < 6) {
                memset(cur_line, 0xAA, bytes_per_line);
            }

            /* Center test graphic */
            if (y >= height_dots / 4 && y <= 3 * height_dots / 4) {
                uint32_t center_byte = bytes_per_line / 2;
                cur_line[center_byte] ^= 0xFF;
                if ((y % 40) == 0) {
                    for (uint32_t x = center_byte - 15; x <= center_byte + 15; ++x) {
                        if (x < bytes_per_line) cur_line[x] = 0xFF;
                    }
                }
            }
        }

        size_t enc_len = 0;
        if (y % 64 == 0) {
            hl2140_block_flush(blk);
            enc_len = hl2140_encode_line(cur_line, NULL, bytes_per_line, enc_buf, bytes_per_line + 64);
        } else {
            enc_len = hl2140_encode_line(cur_line, ref_line, bytes_per_line, enc_buf, bytes_per_line + 64);
        }

        hl2140_block_add_line(blk, enc_buf, enc_len);
        memcpy(ref_line, cur_line, bytes_per_line);
    }

    hl2140_block_flush(blk);
    hl2140_block_destroy(blk);

    free(cur_line);
    free(ref_line);
    free(enc_buf);

    hl2140_write_page_trailer(stream);
    hl2140_write_job_trailer(stream, &job);
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "--info") == 0) {
        hl2140_device_t *dev = NULL;
        int ret = hl2140_usb_open(&dev);
        if (ret != 0) {
            fprintf(stderr, "Error: Could not open Brother HL-2140 over USB (code: %d)\n", ret);
            return 1;
        }

        char dev_id[512] = {0};
        if (hl2140_usb_get_device_id(dev, dev_id, sizeof(dev_id)) == 0) {
            printf("Device Found: Brother HL-2140 (VID 0x%04X, PID 0x%04X)\n", HL2140_USB_VID, HL2140_USB_PID);
            printf("IEEE-1284 Device ID: %s\n", dev_id);
        } else {
            printf("Connected to USB device, but could not read IEEE-1284 ID.\n");
        }

        hl2140_usb_close(dev);
        return 0;
    }

    if (strcmp(argv[1], "--status") == 0) {
        hl2140_device_t *dev = NULL;
        int ret = hl2140_usb_open(&dev);
        if (ret != 0) {
            fprintf(stderr, "Error: Could not open Brother HL-2140 over USB (code: %d)\n", ret);
            return 1;
        }

        hl2140_status_info_t status;
        if (hl2140_usb_query_status(dev, &status) == 0) {
            printf("=== Brother HL-2140 Status ===\n");
            printf("State:        %s\n", hl2140_state_to_string(status.state));
            if (status.raw_code != 0) {
                printf("Code:         %d\n", status.raw_code);
            }
            if (status.display_message[0]) {
                printf("Message:      %s\n", status.display_message);
            }
            printf("Cover Open:   %s\n", status.is_cover_open ? "YES" : "NO");
            printf("Paper Out:    %s\n", status.is_paper_out ? "YES" : "NO");
            printf("Paper Jam:    %s\n", status.is_paper_jam ? "YES" : "NO");
            printf("Toner Low:    %s\n", status.is_toner_low ? "YES" : "NO");
            printf("Toner Empty:  %s\n", status.is_toner_empty ? "YES" : "NO");
        } else {
            fprintf(stderr, "Failed to retrieve status.\n");
        }

        hl2140_usb_close(dev);
        return 0;
    }

    if (strcmp(argv[1], "--send-raw") == 0) {
        if (argc < 3) {
            fprintf(stderr, "Error: missing input file for --send-raw\n");
            return 1;
        }

        FILE *f = fopen(argv[2], "rb");
        if (!f) {
            perror("fopen");
            return 1;
        }

        hl2140_device_t *dev = NULL;
        int ret = hl2140_usb_open(&dev);
        if (ret != 0) {
            fprintf(stderr, "Error: Could not open Brother HL-2140 over USB (code: %d)\n", ret);
            fclose(f);
            return 1;
        }

        uint8_t buffer[4096];
        size_t n;
        size_t total_sent = 0;
        printf("Sending %s to Brother HL-2140...\n", argv[2]);

        while ((n = fread(buffer, 1, sizeof(buffer), f)) > 0) {
            int sent = hl2140_usb_write(dev, buffer, n, 5000);
            if (sent < 0) {
                fprintf(stderr, "\nUSB write error: %d\n", sent);
                break;
            }
            total_sent += sent;
        }

        printf("Done! Sent %zu bytes.\n", total_sent);
        fclose(f);
        hl2140_usb_close(dev);
        return 0;
    }

    if (strcmp(argv[1], "--print-test-page") == 0) {
        hl2140_resolution_t res = HL2140_RES_600;
        hl2140_paper_size_t paper = HL2140_PAPER_A4;
        const char *out_file = NULL;

        for (int i = 2; i < argc; ++i) {
            if (strcmp(argv[i], "--resolution") == 0 && i + 1 < argc) {
                int r = atoi(argv[++i]);
                if (r == 300) res = HL2140_RES_300;
                else if (r == 1200) res = HL2140_RES_1200;
                else res = HL2140_RES_600;
            } else if (strcmp(argv[i], "--paper") == 0 && i + 1 < argc) {
                const char *p = argv[++i];
                if (strcasecmp(p, "Letter") == 0) paper = HL2140_PAPER_LETTER;
                else paper = HL2140_PAPER_A4;
            } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
                out_file = argv[++i];
            }
        }

        if (out_file) {
            FILE *f = fopen(out_file, "wb");
            if (!f) {
                perror("fopen");
                return 1;
            }
            printf("Generating test pattern to file: %s (Resolution: %d dpi)...\n", out_file, (int)res);
            generate_test_pattern(f, res, paper);
            fclose(f);
            printf("Saved successfully to %s\n", out_file);
        } else {
            /* Direct print over USB */
            hl2140_device_t *dev = NULL;
            int ret = hl2140_usb_open(&dev);
            if (ret != 0) {
                fprintf(stderr, "Error: Could not open Brother HL-2140 over USB (code: %d)\n", ret);
                return 1;
            }

            char temp_path[] = "/tmp/hl2140_test_XXXXXX.prn";
            int fd = mkstemps(temp_path, 4);
            if (fd < 0) {
                perror("mkstemps");
                hl2140_usb_close(dev);
                return 1;
            }

            FILE *f = fdopen(fd, "wb+");
            printf("Generating test page (%d dpi)...\n", (int)res);
            generate_test_pattern(f, res, paper);
            rewind(f);

            printf("Streaming test page to Brother HL-2140 over USB...\n");
            uint8_t buffer[4096];
            size_t n;
            size_t total_sent = 0;

            while ((n = fread(buffer, 1, sizeof(buffer), f)) > 0) {
                int sent = hl2140_usb_write(dev, buffer, n, 5000);
                if (sent < 0) {
                    fprintf(stderr, "\nUSB write error: %d\n", sent);
                    break;
                }
                total_sent += sent;
            }

            printf("Complete! Transferred %zu bytes to printer.\n", total_sent);
            fclose(f);
            remove(temp_path);
            hl2140_usb_close(dev);
        }
        return 0;
    }

    print_usage(argv[0]);
    return 1;
}
