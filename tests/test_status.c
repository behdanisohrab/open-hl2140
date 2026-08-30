#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "hl2140_status.h"

static void test_status_parsing_ready(void) {
    const char *pjl_resp = "@PJL USTATUS DEVICE\r\nCODE=10001\r\nDISPLAY=\"READY\"\r\nONLINE=TRUE\r\n\x0c";
    hl2140_status_info_t status;

    int ret = hl2140_parse_pjl_status(pjl_resp, &status);
    assert(ret == 0);
    assert(status.state == HL2140_STATE_READY);
    assert(status.raw_code == 10001);
    assert(strcmp(status.display_message, "READY") == 0);
    assert(!status.is_cover_open);
    assert(!status.is_paper_jam);
    assert(!status.is_toner_low);
    printf("test_status_parsing_ready passed.\n");
}

static void test_status_parsing_paper_jam(void) {
    const char *pjl_resp = "@PJL USTATUS DEVICE\r\nCODE=30003\r\nDISPLAY=\"JAM INSIDE\"\r\nONLINE=FALSE\r\n\x0c";
    hl2140_status_info_t status;

    int ret = hl2140_parse_pjl_status(pjl_resp, &status);
    assert(ret == 0);
    assert(status.state == HL2140_STATE_PAPER_JAM);
    assert(status.raw_code == 30003);
    assert(status.is_paper_jam == true);
    printf("test_status_parsing_paper_jam passed.\n");
}

static void test_status_parsing_toner_low(void) {
    const char *pjl_resp = "@PJL USTATUS DEVICE\r\nCODE=30004\r\nDISPLAY=\"TONER LOW\"\r\nONLINE=TRUE\r\n\x0c";
    hl2140_status_info_t status;

    int ret = hl2140_parse_pjl_status(pjl_resp, &status);
    assert(ret == 0);
    assert(status.state == HL2140_STATE_TONER_LOW);
    assert(status.raw_code == 30004);
    assert(status.is_toner_low == true);
    printf("test_status_parsing_toner_low passed.\n");
}

int main(void) {
    printf("Running Status Unit Tests...\n");
    test_status_parsing_ready();
    test_status_parsing_paper_jam();
    test_status_parsing_toner_low();
    printf("All Status Unit Tests PASSED.\n");
    return 0;
}
