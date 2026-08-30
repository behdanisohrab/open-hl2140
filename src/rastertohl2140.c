#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <cups/cups.h>
#include <cups/raster.h>
#include "hl2140_protocol.h"
#include "hl2140_encoder.h"

static void dither_gray8_line_floyd_steinberg(
    const uint8_t *gray_in,
    uint32_t width,
    int32_t *err_curr,
    int32_t *err_next,
    uint8_t *mono_out,
    bool invert_input
) {
    uint32_t bytes_per_line = (width + 7) / 8;
    memset(mono_out, 0, bytes_per_line);
    memset(err_next, 0, (width + 2) * sizeof(int32_t));

    for (uint32_t x = 0; x < width; ++x) {
        int32_t val = (int32_t)(invert_input ? (255 - gray_in[x]) : gray_in[x]);
        val += err_curr[x + 1];

        if (val < 0) val = 0;
        if (val > 255) val = 255;

        uint8_t bit = 0;
        int32_t error = 0;

        /* In Brother laser printers: 1 bit = Toner / Black, 0 bit = White / No toner */
        if (val < 128) {
            bit = 1;
            error = val - 0;
        } else {
            bit = 0;
            error = val - 255;
        }

        if (bit) {
            mono_out[x / 8] |= (uint8_t)(1 << (7 - (x % 8)));
        }

        /* Floyd-Steinberg error distribution */
        err_curr[x + 2] += (error * 7) / 16;
        err_next[x]     += (error * 3) / 16;
        err_next[x + 1] += (error * 5) / 16;
        err_next[x + 2] += (error * 1) / 16;
    }
}

static void rgb24_to_gray8(const uint8_t *rgb_in, uint32_t width, uint8_t *gray_out) {
    for (uint32_t x = 0; x < width; ++x) {
        uint32_t r = rgb_in[x * 3 + 0];
        uint32_t g = rgb_in[x * 3 + 1];
        uint32_t b = rgb_in[x * 3 + 2];
        /* Standard ITU-R BT.601 luma formula */
        gray_out[x] = (uint8_t)((r * 299 + g * 587 + b * 114) / 1000);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 6 || argc > 7) {
        fprintf(stderr, "Usage: %s <job-id> <user> <title> <copies> <options> [filename]\n", argv[0]);
        return 1;
    }

    const char *job_id = argv[1];
    const char *user = argv[2];
    const char *title = argv[3];
    int copies = atoi(argv[4]);
    const char *options_str = argv[5];
    const char *filename = (argc == 7) ? argv[6] : NULL;

    (void)job_id;
    (void)user;

    int fd = 0;
    if (filename) {
        fd = open(filename, O_RDONLY);
        if (fd < 0) {
            perror("ERROR: Unable to open input raster file");
            return 1;
        }
    }

    cups_raster_t *ras = cupsRasterOpen(fd, CUPS_RASTER_READ);
    if (!ras) {
        fprintf(stderr, "ERROR: Unable to read CUPS/PWG raster stream from input.\n");
        if (filename) close(fd);
        return 1;
    }

    /* Parse options */
    int num_options = 0;
    cups_option_t *options = NULL;
    num_options = cupsParseOptions(options_str, num_options, &options);

    hl2140_econo_mode_t econo = HL2140_ECONO_OFF;
    const char *toner_save = cupsGetOption("TonerSave", num_options, options);
    if (toner_save && (strcasecmp(toner_save, "True") == 0 || strcasecmp(toner_save, "On") == 0)) {
        econo = HL2140_ECONO_ON;
    }

    hl2140_media_type_t media_type = HL2140_MEDIA_REGULAR;
    const char *opt_media = cupsGetOption("MediaType", num_options, options);
    if (opt_media) {
        if (strcasecmp(opt_media, "Thin") == 0) media_type = HL2140_MEDIA_THIN;
        else if (strcasecmp(opt_media, "Thick") == 0) media_type = HL2140_MEDIA_THICK;
        else if (strcasecmp(opt_media, "Recycled") == 0) media_type = HL2140_MEDIA_RECYCLED;
        else if (strcasecmp(opt_media, "Bond") == 0) media_type = HL2140_MEDIA_BOND;
        else if (strcasecmp(opt_media, "Transparency") == 0) media_type = HL2140_MEDIA_TRANSPARENCY;
        else if (strcasecmp(opt_media, "Envelope") == 0) media_type = HL2140_MEDIA_ENV;
    }

    cups_page_header2_t header;
    bool job_started = false;
    hl2140_job_config_t job_config;
    memset(&job_config, 0, sizeof(job_config));

    uint32_t page_num = 0;
    while (cupsRasterReadHeader2(ras, &header)) {
        page_num++;
        fprintf(stderr, "PAGE: %u %u\n", page_num, header.NumCopies ? header.NumCopies : 1);

        if (!job_started) {
            job_config.job_name = (title && title[0]) ? title : "CUPS_Job";
            job_config.resolution = (header.HWResolution[0] >= 1200) ? HL2140_RES_1200 :
                                    ((header.HWResolution[0] <= 300) ? HL2140_RES_300 : HL2140_RES_600);
            job_config.media_type = media_type;
            job_config.econo_mode = econo;
            job_config.copies = copies > 1 ? copies : 1;

            if (strcasecmp(header.cupsPageSizeName, "Letter") == 0) {
                job_config.paper_size = HL2140_PAPER_LETTER;
            } else if (strcasecmp(header.cupsPageSizeName, "Legal") == 0) {
                job_config.paper_size = HL2140_PAPER_LEGAL;
            } else if (strcasecmp(header.cupsPageSizeName, "A5") == 0) {
                job_config.paper_size = HL2140_PAPER_A5;
            } else if (strcasecmp(header.cupsPageSizeName, "A6") == 0) {
                job_config.paper_size = HL2140_PAPER_A6;
            } else {
                job_config.paper_size = HL2140_PAPER_A4;
            }

            hl2140_write_job_header(stdout, &job_config);
            job_started = true;
        }

        hl2140_page_config_t page_config = {
            .width_pixels = header.cupsWidth,
            .height_pixels = header.cupsHeight,
            .bytes_per_line = (header.cupsWidth + 7) / 8,
            .resolution = job_config.resolution
        };

        hl2140_write_page_header(stdout, &job_config, &page_config);

        uint32_t width = header.cupsWidth;
        uint32_t height = header.cupsHeight;
        uint32_t mono_bytes_per_line = (width + 7) / 8;

        uint8_t *raw_line_in = (uint8_t *)malloc(header.cupsBytesPerLine);
        uint8_t *mono_line = (uint8_t *)malloc(mono_bytes_per_line);
        uint8_t *ref_line = (uint8_t *)calloc(1, mono_bytes_per_line);
        uint8_t *enc_line_buf = (uint8_t *)malloc(mono_bytes_per_line + 64);

        int32_t *err_curr = (int32_t *)calloc(width + 2, sizeof(int32_t));
        int32_t *err_next = (int32_t *)calloc(width + 2, sizeof(int32_t));

        hl2140_block_t *blk = hl2140_block_create(stdout);

        for (uint32_t y = 0; y < height; ++y) {
            if (cupsRasterReadPixels(ras, raw_line_in, header.cupsBytesPerLine) == 0) {
                break;
            }

            if (header.cupsBitsPerPixel == 8) {
                /* 8-bit Grayscale: apply Floyd-Steinberg error diffusion */
                bool invert = (header.cupsColorSpace == CUPS_CSPACE_K);
                dither_gray8_line_floyd_steinberg(raw_line_in, width, err_curr, err_next, mono_line, invert);
                int32_t *tmp = err_curr;
                err_curr = err_next;
                err_next = tmp;
            } else if (header.cupsBitsPerPixel == 24) {
                /* 24-bit RGB: convert to gray8 and error diffuse */
                uint8_t *temp_gray = (uint8_t *)malloc(width);
                if (temp_gray) {
                    rgb24_to_gray8(raw_line_in, width, temp_gray);
                    dither_gray8_line_floyd_steinberg(temp_gray, width, err_curr, err_next, mono_line, false);
                    free(temp_gray);
                    int32_t *tmp = err_curr;
                    err_curr = err_next;
                    err_next = tmp;
                }
            } else {
                /* 1-bit direct raster */
                memcpy(mono_line, raw_line_in, mono_bytes_per_line);
            }

            /* Encode line into Brother 1030m block stream */
            size_t enc_len = 0;
            if (y % 64 == 0) {
                hl2140_block_flush(blk);
                enc_len = hl2140_encode_line(mono_line, NULL, mono_bytes_per_line, enc_line_buf, mono_bytes_per_line + 64);
            } else {
                enc_len = hl2140_encode_line(mono_line, ref_line, mono_bytes_per_line, enc_line_buf, mono_bytes_per_line + 64);
            }

            hl2140_block_add_line(blk, enc_line_buf, enc_len);
            memcpy(ref_line, mono_line, mono_bytes_per_line);
        }

        hl2140_block_flush(blk);
        hl2140_block_destroy(blk);

        free(raw_line_in);
        free(mono_line);
        free(ref_line);
        free(enc_line_buf);
        free(err_curr);
        free(err_next);

        hl2140_write_page_trailer(stdout);
    }

    if (job_started) {
        hl2140_write_job_trailer(stdout, &job_config);
    }

    cupsFreeOptions(num_options, options);
    cupsRasterClose(ras);
    if (filename) close(fd);

    return 0;
}
