#ifndef HL2140_ENCODER_H
#define HL2140_ENCODER_H

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hl2140_block hl2140_block_t;

bool hl2140_is_line_blank(const uint8_t *line, size_t bytes_per_line);

size_t hl2140_encode_line(const uint8_t *line, const uint8_t *reference, size_t bytes_per_line, uint8_t *out, size_t max_out);

hl2140_block_t *hl2140_block_create(FILE *stream);
void hl2140_block_destroy(hl2140_block_t *blk);
int hl2140_block_add_line(hl2140_block_t *blk, const uint8_t *enc_data, size_t enc_len);
int hl2140_block_flush(hl2140_block_t *blk);

#ifdef __cplusplus
}
#endif

#endif /* HL2140_ENCODER_H */
