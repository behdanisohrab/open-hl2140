#include "hl2140_protocol.h"
#include <string.h>

const char *hl2140_media_type_to_pjl(hl2140_media_type_t media) {
    switch (media) {
        case HL2140_MEDIA_THIN:          return "THIN";
        case HL2140_MEDIA_THICK:         return "THICK";
        case HL2140_MEDIA_THICKERPAPER:  return "THICKERPAPER";
        case HL2140_MEDIA_BOND:          return "BOND";
        case HL2140_MEDIA_TRANSPARENCY:  return "TRANSPARENCY";
        case HL2140_MEDIA_ENV:           return "ENV";
        case HL2140_MEDIA_ENVTHICK:      return "ENVTHICK";
        case HL2140_MEDIA_ENVTHIN:       return "ENVTHIN";
        case HL2140_MEDIA_RECYCLED:      return "RECYCLED";
        case HL2140_MEDIA_REGULAR:
        default:                         return "REGULAR";
    }
}

const char *hl2140_paper_size_to_pjl(hl2140_paper_size_t paper) {
    switch (paper) {
        case HL2140_PAPER_LETTER:    return "LETTER";
        case HL2140_PAPER_LEGAL:     return "LEGAL";
        case HL2140_PAPER_EXECUTIVE: return "EXECUTIVE";
        case HL2140_PAPER_A5:        return "A5";
        case HL2140_PAPER_A6:        return "A6";
        case HL2140_PAPER_B5:        return "B5";
        case HL2140_PAPER_JISB5:     return "JISB5";
        case HL2140_PAPER_A4:
        default:                     return "A4";
    }
}

int hl2140_write_job_header(FILE *stream, const hl2140_job_config_t *config) {
    if (!stream || !config) return -1;

    const char *job_name = config->job_name ? config->job_name : "HL2140_Job";

    /* 128 zero-byte preamble required by Brother printers to synchronize USB FIFO */
    uint8_t zeros[128] = {0};
    fwrite(zeros, 1, sizeof(zeros), stream);

    /* Universal Exit Language & PJL Introduction */
    fprintf(stream, "\x1b%%-12345X@PJL\n");
    fprintf(stream, "@PJL JOB NAME=\"%s\"\n", job_name);

    return fflush(stream);
}

int hl2140_write_page_header(FILE *stream, const hl2140_job_config_t *job, const hl2140_page_config_t *page) {
    if (!stream || !job || !page) return -1;

    const char *media_str = hl2140_media_type_to_pjl(job->media_type);
    const char *paper_str = hl2140_paper_size_to_pjl(job->paper_size);
    int res = (page->resolution > 0) ? (int)page->resolution : 600;

    fprintf(stream, "\x1b%%-12345X@PJL\n");
    if (res != 1200) {
        fprintf(stream, "@PJL SET RAS1200MODE = FALSE\n");
        fprintf(stream, "@PJL SET RESOLUTION = %d\n", res);
    } else {
        fprintf(stream, "@PJL SET RAS1200MODE = TRUE\n");
        fprintf(stream, "@PJL SET RESOLUTION = 600\n");
    }

    fprintf(stream, "@PJL SET ECONOMODE = %s\n", job->econo_mode == HL2140_ECONO_ON ? "ON" : "OFF");
    fprintf(stream, "@PJL SET SOURCETRAY = AUTO\n");
    fprintf(stream, "@PJL SET MEDIATYPE = %s\n", media_str);
    fprintf(stream, "@PJL SET PAPER = %s\n", paper_str);
    fprintf(stream, "@PJL SET PAGEPROTECT = AUTO\n");
    fprintf(stream, "@PJL SET ORIENTATION = PORTRAIT\n");
    fprintf(stream, "@PJL ENTER LANGUAGE = PCL\n");

    /* PCL Reset & Copies */
    fprintf(stream, "\x1b\x45");
    fprintf(stream, "\x1b&l%uX", job->copies > 1 ? job->copies : 1);

    /* Start Brother 1030m raster compression */
    fprintf(stream, "\x1b*b1030m");

    return fflush(stream);
}

int hl2140_write_page_trailer(FILE *stream) {
    if (!stream) return -1;

    /* End Brother 1030M mode and Form Feed (Page Eject) */
    fprintf(stream, "1030M\x0c");
    return fflush(stream);
}

int hl2140_write_job_trailer(FILE *stream, const hl2140_job_config_t *config) {
    if (!stream) return -1;
    const char *job_name = (config && config->job_name) ? config->job_name : "HL2140_Job";

    fprintf(stream, "\x1b%%-12345X@PJL\n");
    fprintf(stream, "@PJL EOJ NAME=\"%s\"\n", job_name);
    fprintf(stream, "\x1b%%-12345X\n");
    return fflush(stream);
}
