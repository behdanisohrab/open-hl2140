#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "hl2140_encoder.h"

static void test_blank_line_encoding(void) {
    uint8_t blank[128] = {0};
    uint8_t enc[128] = {0};

    size_t len = hl2140_encode_line(blank, NULL, sizeof(blank), enc, sizeof(enc));
    assert(len == 1);
    assert(enc[0] == 0xFF);
    printf("test_blank_line_encoding passed.\n");
}

static void test_block_creation_and_flush(void) {
    char mem_buf[4096] = {0};
    FILE *stream = fmemopen(mem_buf, sizeof(mem_buf), "w");
    assert(stream != NULL);

    hl2140_block_t *blk = hl2140_block_create(stream);
    assert(blk != NULL);

    uint8_t line[64];
    memset(line, 0xAA, sizeof(line));
    uint8_t enc[128] = {0};

    size_t enc_len = hl2140_encode_line(line, NULL, sizeof(line), enc, sizeof(enc));
    assert(enc_len > 0);

    int ret = hl2140_block_add_line(blk, enc, enc_len);
    assert(ret == 0);
    ret = hl2140_block_flush(blk);
    assert(ret == 0);
    hl2140_block_destroy(blk);
    fclose(stream);

    assert(strstr(mem_buf, "w") != NULL);
    printf("test_block_creation_and_flush passed.\n");
}

int main(void) {
    printf("Running Encoder Unit Tests...\n");
    test_blank_line_encoding();
    test_block_creation_and_flush();
    printf("All Encoder Unit Tests PASSED.\n");
    return 0;
}
