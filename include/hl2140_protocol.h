#ifndef HL2140_PROTOCOL_H
#define HL2140_PROTOCOL_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HL2140_USB_VID 0x04F9
#define HL2140_USB_PID 0x0033

typedef enum {
    HL2140_RES_300  = 300,
    HL2140_RES_600  = 600,
    HL2140_RES_1200 = 1200
} hl2140_resolution_t;

typedef enum {
    HL2140_MEDIA_REGULAR = 0,
    HL2140_MEDIA_THICK,
    HL2140_MEDIA_THICKERPAPER,
    HL2140_MEDIA_TRANSPARENCY,
    HL2140_MEDIA_THIN,
    HL2140_MEDIA_BOND,
    HL2140_MEDIA_ENV,
    HL2140_MEDIA_ENVTHICK,
    HL2140_MEDIA_ENVTHIN,
    HL2140_MEDIA_RECYCLED
} hl2140_media_type_t;

typedef enum {
    HL2140_PAPER_LETTER = 0,
    HL2140_PAPER_LEGAL,
    HL2140_PAPER_EXECUTIVE,
    HL2140_PAPER_A4,
    HL2140_PAPER_A5,
    HL2140_PAPER_A6,
    HL2140_PAPER_B5,
    HL2140_PAPER_JISB5,
    HL2140_PAPER_CUSTOM
} hl2140_paper_size_t;

typedef enum {
    HL2140_ECONO_OFF = 0,
    HL2140_ECONO_ON  = 1
} hl2140_econo_mode_t;

typedef struct {
    const char *job_name;
    hl2140_resolution_t resolution;
    hl2140_media_type_t media_type;
    hl2140_paper_size_t paper_size;
    hl2140_econo_mode_t econo_mode;
    uint32_t copies;
} hl2140_job_config_t;

typedef struct {
    uint32_t width_pixels;
    uint32_t height_pixels;
    uint32_t bytes_per_line;
    hl2140_resolution_t resolution;
} hl2140_page_config_t;

const char *hl2140_media_type_to_pjl(hl2140_media_type_t media);
const char *hl2140_paper_size_to_pjl(hl2140_paper_size_t paper);

int hl2140_write_job_header(FILE *stream, const hl2140_job_config_t *config);
int hl2140_write_page_header(FILE *stream, const hl2140_job_config_t *job, const hl2140_page_config_t *page);
int hl2140_write_page_trailer(FILE *stream);
int hl2140_write_job_trailer(FILE *stream, const hl2140_job_config_t *config);

#ifdef __cplusplus
}
#endif

#endif /* HL2140_PROTOCOL_H */
