#include "hl2140_encoder.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#define MAX_BLOCK_SIZE 16350

static void write_overflow(int value, uint8_t *out, size_t *out_len, size_t max_out) {
    if (value >= 0) {
        if (value < 255) {
            if (*out_len < max_out) out[(*out_len)++] = (uint8_t)value;
        } else {
            int q = value / 255;
            int r = value % 255;
            for (int i = 0; i < q; ++i) {
                if (*out_len < max_out) out[(*out_len)++] = 255;
            }
            if (*out_len < max_out) out[(*out_len)++] = (uint8_t)r;
        }
    }
}

static void write_substitute(int offset, const uint8_t *data, size_t count, uint8_t *out, size_t *out_len, size_t max_out) {
    const int offset_max = 15;
    const int count_max = 7;
    int c = (int)count - 1;

    int offset_low = (offset < offset_max) ? offset : offset_max;
    int count_low = (c < count_max) ? c : count_max;

    if (*out_len < max_out) {
        out[(*out_len)++] = (uint8_t)((offset_low << 3) | count_low);
    }
    write_overflow(offset - offset_max, out, out_len, max_out);
    write_overflow(c - count_max, out, out_len, max_out);

    if (*out_len + count <= max_out) {
        memcpy(out + *out_len, data, count);
        *out_len += count;
    }
}

static void write_repeat(int offset, int count, uint8_t val, uint8_t *out, size_t *out_len, size_t max_out) {
    const int offset_max = 3;
    const int count_max = 31;
    int c = count - 2;

    int offset_low = (offset < offset_max) ? offset : offset_max;
    int count_low = (c < count_max) ? c : count_max;

    if (*out_len < max_out) {
        out[(*out_len)++] = (uint8_t)(128 | (offset_low << 5) | count_low);
    }
    write_overflow(offset - offset_max, out, out_len, max_out);
    write_overflow(c - count_max, out, out_len, max_out);

    if (*out_len < max_out) {
        out[(*out_len)++] = val;
    }
}

bool hl2140_is_line_blank(const uint8_t *line, size_t bytes_per_line) {
    if (!line) return true;
    for (size_t i = 0; i < bytes_per_line; ++i) {
        if (line[i] != 0x00) return false;
    }
    return true;
}

size_t hl2140_encode_line(const uint8_t *line, const uint8_t *reference, size_t bytes_per_line, uint8_t *out, size_t max_out) {
    if (hl2140_is_line_blank(line, bytes_per_line)) {
        if (max_out >= 1) {
            out[0] = 0xFF;
            return 1;
        }
        return 0;
    }

    if (!reference) {
        size_t out_len = 1;
        out[0] = 1; /* 1 edit */
        write_substitute(0, line, bytes_per_line, out, &out_len, max_out);
        return out_len;
    }

    size_t out_len = 1;
    int num_edits = 0;
    const int max_edits = 254;
    size_t i = 0;

    while (i < bytes_per_line) {
        size_t skip_start = i;
        while (i < bytes_per_line && line[i] == reference[i]) {
            i++;
        }
        if (i == bytes_per_line) break;

        int offset = (int)(i - skip_start);

        /* Check for repeat run */
        size_t r = 1;
        while (i + r < bytes_per_line && line[i + r] == line[i]) {
            r++;
        }

        if (r >= 3 || (r >= 2 && i + r == bytes_per_line)) {
            write_repeat(offset, (int)r, line[i], out, &out_len, max_out);
            num_edits++;
            i += r;
        } else {
            /* Check substitute run */
            size_t sub_start = i;
            while (i < bytes_per_line) {
                if (i + 1 < bytes_per_line && line[i] == reference[i] && line[i + 1] == reference[i + 1]) {
                    break;
                }
                if (i + 2 < bytes_per_line && line[i] == line[i + 1] && line[i] == line[i + 2]) {
                    break;
                }
                i++;
            }
            if (i == sub_start) i++;
            write_substitute(offset, line + sub_start, i - sub_start, out, &out_len, max_out);
            num_edits++;
        }

        if (num_edits >= max_edits) {
            if (i < bytes_per_line) {
                write_substitute(0, line + i, bytes_per_line - i, out, &out_len, max_out);
                num_edits++;
            }
            break;
        }
    }

    out[0] = (uint8_t)num_edits;
    return out_len;
}

struct hl2140_block {
    FILE *stream;
    uint8_t *buffer;
    size_t buffer_size;
    size_t bytes_used;
    uint32_t line_count;
};

hl2140_block_t *hl2140_block_create(FILE *stream) {
    hl2140_block_t *blk = (hl2140_block_t *)calloc(1, sizeof(hl2140_block_t));
    if (!blk) return NULL;
    blk->stream = stream;
    blk->buffer_size = 65536;
    blk->buffer = (uint8_t *)malloc(blk->buffer_size);
    if (!blk->buffer) {
        free(blk);
        return NULL;
    }
    return blk;
}

void hl2140_block_destroy(hl2140_block_t *blk) {
    if (!blk) return;
    if (blk->buffer) free(blk->buffer);
    free(blk);
}

int hl2140_block_flush(hl2140_block_t *blk) {
    if (!blk || blk->line_count == 0) return 0;

    /* Block Header: %dw\0%c */
    fprintf(blk->stream, "%zdw%c%c", blk->bytes_used + 2, 0, (uint8_t)blk->line_count);
    fwrite(blk->buffer, 1, blk->bytes_used, blk->stream);

    blk->bytes_used = 0;
    blk->line_count = 0;
    return 0;
}

int hl2140_block_add_line(hl2140_block_t *blk, const uint8_t *enc_data, size_t enc_len) {
    if (!blk || !enc_data || enc_len == 0) return -1;

    if (blk->bytes_used + enc_len >= MAX_BLOCK_SIZE) {
        hl2140_block_flush(blk);
    }

    if (blk->bytes_used + enc_len > blk->buffer_size) {
        blk->buffer_size = (blk->bytes_used + enc_len) * 2;
        blk->buffer = (uint8_t *)realloc(blk->buffer, blk->buffer_size);
        if (!blk->buffer) return -1;
    }

    memcpy(blk->buffer + blk->bytes_used, enc_data, enc_len);
    blk->bytes_used += enc_len;
    blk->line_count++;
    return 0;
}
