#include "hl2140_status.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

const char *hl2140_state_to_string(hl2140_printer_state_t state) {
    switch (state) {
        case HL2140_STATE_READY:        return "Ready";
        case HL2140_STATE_PRINTING:     return "Printing";
        case HL2140_STATE_WARMING_UP:   return "Warming Up";
        case HL2140_STATE_SLEEP:        return "Sleep";
        case HL2140_STATE_COVER_OPEN:   return "Cover Open";
        case HL2140_STATE_PAPER_OUT:    return "Paper Out / Tray Empty";
        case HL2140_STATE_PAPER_JAM:    return "Paper Jam";
        case HL2140_STATE_TONER_LOW:    return "Toner Low";
        case HL2140_STATE_TONER_EMPTY:  return "Toner Empty";
        case HL2140_STATE_ERROR:        return "Service Error";
        case HL2140_STATE_UNKNOWN:
        default:                        return "Unknown";
    }
}

int hl2140_parse_pjl_status(const char *pjl_response, hl2140_status_info_t *out_status) {
    if (!pjl_response || !out_status) return -1;

    memset(out_status, 0, sizeof(hl2140_status_info_t));
    out_status->state = HL2140_STATE_UNKNOWN;

    /* Parse CODE=<number> if present */
    const char *code_str = strstr(pjl_response, "CODE=");
    if (code_str) {
        out_status->raw_code = atoi(code_str + 5);
        switch (out_status->raw_code) {
            case 10001:
                out_status->state = HL2140_STATE_READY;
                break;
            case 10002:
                out_status->state = HL2140_STATE_PRINTING;
                break;
            case 10003:
                out_status->state = HL2140_STATE_WARMING_UP;
                break;
            case 10006:
                out_status->state = HL2140_STATE_SLEEP;
                break;
            case 30001:
                out_status->state = HL2140_STATE_COVER_OPEN;
                out_status->is_cover_open = true;
                break;
            case 30002:
                out_status->state = HL2140_STATE_PAPER_OUT;
                out_status->is_paper_out = true;
                break;
            case 30003:
                out_status->state = HL2140_STATE_PAPER_JAM;
                out_status->is_paper_jam = true;
                break;
            case 30004:
                out_status->state = HL2140_STATE_TONER_LOW;
                out_status->is_toner_low = true;
                break;
            case 30005:
                out_status->state = HL2140_STATE_TONER_EMPTY;
                out_status->is_toner_empty = true;
                break;
            default:
                if (out_status->raw_code >= 40000) {
                    out_status->state = HL2140_STATE_ERROR;
                }
                break;
        }
    }

    /* Parse DISPLAY="..." if present */
    const char *disp_str = strstr(pjl_response, "DISPLAY=\"");
    if (disp_str) {
        disp_str += 9;
        const char *disp_end = strchr(disp_str, '\"');
        if (disp_end) {
            size_t len = (size_t)(disp_end - disp_str);
            if (len >= sizeof(out_status->display_message)) {
                len = sizeof(out_status->display_message) - 1;
            }
            strncpy(out_status->display_message, disp_str, len);
            out_status->display_message[len] = '\0';
        }
    }

    /* Fallback string matching */
    if (out_status->state == HL2140_STATE_UNKNOWN) {
        if (strstr(pjl_response, "READY")) {
            out_status->state = HL2140_STATE_READY;
        } else if (strstr(pjl_response, "PRINTING")) {
            out_status->state = HL2140_STATE_PRINTING;
        } else if (strstr(pjl_response, "SLEEP")) {
            out_status->state = HL2140_STATE_SLEEP;
        } else if (strstr(pjl_response, "JAM")) {
            out_status->state = HL2140_STATE_PAPER_JAM;
            out_status->is_paper_jam = true;
        } else if (strstr(pjl_response, "COVER")) {
            out_status->state = HL2140_STATE_COVER_OPEN;
            out_status->is_cover_open = true;
        } else if (strstr(pjl_response, "TONER")) {
            out_status->state = HL2140_STATE_TONER_LOW;
            out_status->is_toner_low = true;
        }
    }

    return 0;
}
