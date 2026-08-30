#ifndef HL2140_STATUS_H
#define HL2140_STATUS_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HL2140_STATE_UNKNOWN = 0,
    HL2140_STATE_READY,
    HL2140_STATE_PRINTING,
    HL2140_STATE_WARMING_UP,
    HL2140_STATE_SLEEP,
    HL2140_STATE_COVER_OPEN,
    HL2140_STATE_PAPER_OUT,
    HL2140_STATE_PAPER_JAM,
    HL2140_STATE_TONER_LOW,
    HL2140_STATE_TONER_EMPTY,
    HL2140_STATE_ERROR
} hl2140_printer_state_t;

typedef struct {
    hl2140_printer_state_t state;
    int raw_code;
    char display_message[128];
    bool is_paper_out;
    bool is_cover_open;
    bool is_paper_jam;
    bool is_toner_low;
    bool is_toner_empty;
} hl2140_status_info_t;

/**
 * Parses a PJL status response string into a structured hl2140_status_info_t.
 * Returns 0 on success, -1 on parsing failure.
 */
int hl2140_parse_pjl_status(const char *pjl_response, hl2140_status_info_t *out_status);

/**
 * Returns a human-readable state string.
 */
const char *hl2140_state_to_string(hl2140_printer_state_t state);

#ifdef __cplusplus
}
#endif

#endif /* HL2140_STATUS_H */
