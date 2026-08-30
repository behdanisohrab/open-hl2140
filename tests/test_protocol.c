#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "hl2140_protocol.h"

static void test_pjl_header_and_trailer(void) {
    char mem_buf[4096] = {0};
    FILE *stream = fmemopen(mem_buf, sizeof(mem_buf), "w");
    assert(stream != NULL);

    hl2140_job_config_t config = {
        .job_name = "Invoice_Test",
        .resolution = HL2140_RES_600,
        .media_type = HL2140_MEDIA_REGULAR,
        .paper_size = HL2140_PAPER_A4,
        .econo_mode = HL2140_ECONO_OFF,
        .copies = 1
    };

    hl2140_page_config_t page = {
        .width_pixels = 4800,
        .height_pixels = 6800,
        .bytes_per_line = 600,
        .resolution = HL2140_RES_600
    };

    int ret = hl2140_write_job_header(stream, &config);
    assert(ret == 0);
    ret = hl2140_write_page_header(stream, &config, &page);
    assert(ret == 0);
    ret = hl2140_write_page_trailer(stream);
    assert(ret == 0);
    ret = hl2140_write_job_trailer(stream, &config);
    assert(ret == 0);
    fclose(stream);

    /* Search after the 128-byte zero preamble */
    const char *text = mem_buf + 128;
    assert(strstr(text, "@PJL JOB NAME=\"Invoice_Test\"") != NULL);
    assert(strstr(text, "@PJL SET RESOLUTION = 600") != NULL);
    assert(strstr(text, "@PJL SET MEDIATYPE = REGULAR") != NULL);
    assert(strstr(text, "@PJL SET PAPER = A4") != NULL);
    assert(strstr(text, "@PJL SET ECONOMODE = OFF") != NULL);
    assert(strstr(text, "@PJL ENTER LANGUAGE = PCL") != NULL);
    assert(strstr(text, "\x1b*b1030m") != NULL);
    assert(strstr(text, "1030M\x0c") != NULL);
    assert(strstr(text, "@PJL EOJ NAME=\"Invoice_Test\"") != NULL);
    printf("test_pjl_header_and_trailer passed.\n");
}

int main(void) {
    printf("Running Protocol Unit Tests...\n");
    test_pjl_header_and_trailer();
    printf("All Protocol Unit Tests PASSED.\n");
    return 0;
}
