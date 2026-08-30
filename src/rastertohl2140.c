#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <math.h>
#include <cups/cups.h>
#include <cups/raster.h>
#include "hl2140_protocol.h"
#include "hl2140_encoder.h"

typedef enum {
    DITHER_SMOOTH_FS = 0,   /* Serpentine Floyd-Steinberg with Laser Gamma Compensation */
    DITHER_CLUSTERED = 1,   /* Clustered-dot halftone screen */
    DITHER_THRESHOLD = 2    /* Direct threshold for high-contrast line art */
} hl2140_dither_mode_t;

/* Clustered Halftone Screen Matrix 8x8 (Optimized for electrophotographic laser engines) */
static const uint8_t CLUSTER_MATRIX[8][8] = {
    { 24, 10, 12, 26, 35, 47, 49, 33 },
    {  8,  2,  0, 14, 51, 61, 63, 45 },
    {  6,  4, 16, 22, 53, 59, 57, 43 },
    { 20, 18, 28, 30, 39, 41, 37, 31 },
    { 34, 46, 48, 32, 25, 11, 13, 27 },
    { 50, 60, 62, 44,  9,  3,  1, 15 },
    { 52, 58, 56, 42,  7,  5, 17, 23 },
    { 38, 40, 36, 29, 21, 19, 28, 31 }
};

static uint8_t s_gamma_lut[256];
static bool s_gamma_init = false;

static void init_gamma_lut(float gamma_val) {
    for (int i = 0; i < 256; ++i) {
        float normalized = (float)i / 255.0f;
        float corrected = powf(normalized, gamma_val);
        int val = (int)(corrected * 255.0f + 0.5f);
        if (val < 0) val = 0;
        if (val > 255) val = 255;
        s_gamma_lut[i] = (uint8_t)val;
    }
    s_gamma_init = true;
}

/*
 * Serpentine Floyd-Steinberg error diffusion halftoning with laser dot-gain compensation.
 * Alternates left-to-right on even lines and right-to-left on odd lines to eliminate worm artifacts.
 */
static void dither_density_serpentine_fs(
    const uint8_t *density_in,
    uint32_t width,
    uint32_t y,
    int32_t *err_curr,
    int32_t *err_next,
    uint8_t *mono_out
) {
    uint32_t bytes_per_line = (width + 7) / 8;
    memset(mono_out, 0, bytes_per_line);
    memset(err_next, 0, (width + 2) * sizeof(int32_t));

    if ((y & 1) == 0) {
        /* Even line: Left-to-Right */
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t corrected_density = s_gamma_lut[density_in[x]];
            int32_t val = (int32_t)corrected_density + err_curr[x + 1];

            uint8_t bit;
            int32_t error;

            if (val >= 128) {
                bit = 1;
                error = val - 255;
            } else {
                bit = 0;
                error = val - 0;
            }

            if (bit) {
                mono_out[x / 8] |= (uint8_t)(1 << (7 - (x % 8)));
            }

            err_curr[x + 2] += (error * 7) / 16;
            err_next[x]     += (error * 3) / 16;
            err_next[x + 1] += (error * 5) / 16;
            err_next[x + 2] += (error * 1) / 16;
        }
    } else {
        /* Odd line: Right-to-Left (Serpentine) */
        for (int32_t x = (int32_t)width - 1; x >= 0; --x) {
            uint8_t corrected_density = s_gamma_lut[density_in[x]];
            int32_t val = (int32_t)corrected_density + err_curr[x + 1];

            uint8_t bit;
            int32_t error;

            if (val >= 128) {
                bit = 1;
                error = val - 255;
            } else {
                bit = 0;
                error = val - 0;
            }

            if (bit) {
                mono_out[x / 8] |= (uint8_t)(1 << (7 - (x % 8)));
            }

            err_curr[x]     += (error * 7) / 16;
            err_next[x + 2] += (error * 3) / 16;
            err_next[x + 1] += (error * 5) / 16;
            err_next[x]     += (error * 1) / 16;
        }
    }
}

/*
 * Clustered-dot halftone screening (traditional laser halftone screen).
 */
static void dither_density_clustered(
    const uint8_t *density_in,
    uint32_t width,
    uint32_t y,
    uint8_t *mono_out
) {
    uint32_t bytes_per_line = (width + 7) / 8;
    memset(mono_out, 0, bytes_per_line);
    uint32_t matrix_y = y % 8;

    for (uint32_t x = 0; x < width; ++x) {
        uint8_t corrected_density = s_gamma_lut[density_in[x]];
        uint8_t threshold = (uint8_t)((CLUSTER_MATRIX[matrix_y][x % 8] * 255) / 64);

        if (corrected_density > threshold) {
            mono_out[x / 8] |= (uint8_t)(1 << (7 - (x % 8)));
        }
    }
}

static int process_raster_fd(int raster_fd, const char *title, int copies, const char *options_str) {
    cups_raster_t *ras = cupsRasterOpen(raster_fd, CUPS_RASTER_READ);
    if (!ras) {
        fprintf(stderr, "ERROR: Unable to open CUPS raster stream.\n");
        return 1;
    }

    if (!s_gamma_init) {
        init_gamma_lut(1.65f); /* Standard electrophotographic dot-gain curve */
    }

    int num_options = 0;
    cups_option_t *options = NULL;
    num_options = cupsParseOptions(options_str, num_options, &options);

    hl2140_dither_mode_t dither_mode = DITHER_SMOOTH_FS;
    const char *opt_dither = cupsGetOption("Dither", num_options, options);
    if (opt_dither) {
        if (strcasecmp(opt_dither, "Clustered") == 0 || strcasecmp(opt_dither, "Screen") == 0) {
            dither_mode = DITHER_CLUSTERED;
        } else if (strcasecmp(opt_dither, "Threshold") == 0 || strcasecmp(opt_dither, "Fast") == 0) {
            dither_mode = DITHER_THRESHOLD;
        }
    }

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
        uint8_t *density_line = (uint8_t *)malloc(width);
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
                if (header.cupsColorSpace == CUPS_CSPACE_K) {
                    memcpy(density_line, raw_line_in, width);
                } else {
                    for (uint32_t x = 0; x < width; ++x) {
                        density_line[x] = (uint8_t)(255 - raw_line_in[x]);
                    }
                }

                if (dither_mode == DITHER_CLUSTERED) {
                    dither_density_clustered(density_line, width, y, mono_line);
                } else if (dither_mode == DITHER_THRESHOLD) {
                    memset(mono_line, 0, mono_bytes_per_line);
                    for (uint32_t x = 0; x < width; ++x) {
                        if (density_line[x] >= 128) {
                            mono_line[x / 8] |= (uint8_t)(1 << (7 - (x % 8)));
                        }
                    }
                } else {
                    dither_density_serpentine_fs(density_line, width, y, err_curr, err_next, mono_line);
                    int32_t *tmp = err_curr;
                    err_curr = err_next;
                    err_next = tmp;
                }
            } else if (header.cupsBitsPerPixel == 24) {
                for (uint32_t x = 0; x < width; ++x) {
                    uint32_t r = raw_line_in[x * 3 + 0];
                    uint32_t g = raw_line_in[x * 3 + 1];
                    uint32_t b = raw_line_in[x * 3 + 2];
                    uint32_t luma = (r * 299 + g * 587 + b * 114) / 1000;
                    density_line[x] = (uint8_t)(255 - luma);
                }

                if (dither_mode == DITHER_CLUSTERED) {
                    dither_density_clustered(density_line, width, y, mono_line);
                } else if (dither_mode == DITHER_THRESHOLD) {
                    memset(mono_line, 0, mono_bytes_per_line);
                    for (uint32_t x = 0; x < width; ++x) {
                        if (density_line[x] >= 128) {
                            mono_line[x / 8] |= (uint8_t)(1 << (7 - (x % 8)));
                        }
                    }
                } else {
                    dither_density_serpentine_fs(density_line, width, y, err_curr, err_next, mono_line);
                    int32_t *tmp = err_curr;
                    err_curr = err_next;
                    err_next = tmp;
                }
            } else if (header.cupsBitsPerPixel == 32) {
                if (header.cupsColorSpace == CUPS_CSPACE_CMYK) {
                    for (uint32_t x = 0; x < width; ++x) {
                        density_line[x] = raw_line_in[x * 4 + 3];
                    }
                } else {
                    for (uint32_t x = 0; x < width; ++x) {
                        uint32_t r = raw_line_in[x * 4 + 0];
                        uint32_t g = raw_line_in[x * 4 + 1];
                        uint32_t b = raw_line_in[x * 4 + 2];
                        uint32_t luma = (r * 299 + g * 587 + b * 114) / 1000;
                        density_line[x] = (uint8_t)(255 - luma);
                    }
                }

                if (dither_mode == DITHER_CLUSTERED) {
                    dither_density_clustered(density_line, width, y, mono_line);
                } else {
                    dither_density_serpentine_fs(density_line, width, y, err_curr, err_next, mono_line);
                    int32_t *tmp = err_curr;
                    err_curr = err_next;
                    err_next = tmp;
                }
            } else {
                /* 1-bit direct raster */
                if (header.cupsColorSpace == CUPS_CSPACE_W || header.cupsColorSpace == CUPS_CSPACE_SW) {
                    for (uint32_t i = 0; i < mono_bytes_per_line; ++i) {
                        mono_line[i] = ~raw_line_in[i];
                    }
                } else {
                    memcpy(mono_line, raw_line_in, mono_bytes_per_line);
                }
            }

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
        free(density_line);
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
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc < 6 || argc > 7) {
        fprintf(stderr, "Usage: %s <job-id> <user> <title> <copies> <options> [filename]\n", argv[0]);
        return 1;
    }

    const char *title = argv[3];
    int copies = atoi(argv[4]);
    const char *options_str = argv[5];
    const char *filename = (argc == 7) ? argv[6] : NULL;

    int fd = 0;
    if (filename) {
        fd = open(filename, O_RDONLY);
        if (fd < 0) {
            perror("ERROR: open raster file failed");
            return 1;
        }
    }

    int ret = process_raster_fd(fd, title, copies, options_str);
    if (filename) close(fd);
    return ret;
}
