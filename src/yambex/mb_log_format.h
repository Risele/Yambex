#pragma once

#include <stdint.h>
#include "mb_log.h"
#include "mb_table_port.h"

#if MB_ON_AVR
#include <avr/pgmspace.h>
#endif

typedef void (*MbLogWriteCharFn)(void* ctx, char c);

#define MB_LOG_DECL_STR(name, value) static MB_TABLE_PRE char name[] MB_TABLE_POST = value

/* Compact names keep the text grammar intact while replacing every symbolic
 * name with one stable printable non-digit. Numeric values are unchanged.
 * Event codes A..Z follow the published MB_LogEventId values 1..26.
 */
#if defined(MB_LOG_COMPACT_NAMES)
#define MB_LOG_NAME(full_name, compact_name) compact_name
#else
#define MB_LOG_NAME(full_name, compact_name) full_name
#endif

MB_LOG_DECL_STR(g_mb_log_lvl_e, "E");
MB_LOG_DECL_STR(g_mb_log_lvl_w, "W");
MB_LOG_DECL_STR(g_mb_log_lvl_i, "I");
MB_LOG_DECL_STR(g_mb_log_lvl_d, "D");
MB_LOG_DECL_STR(g_mb_log_lvl_t, "T");
MB_LOG_DECL_STR(g_mb_log_lvl_b, "B");

MB_LOG_DECL_STR(g_mb_log_evt_outer_range_read, MB_LOG_NAME("OUTER_RANGE_READ", "A"));
MB_LOG_DECL_STR(g_mb_log_evt_outer_range_write, MB_LOG_NAME("OUTER_RANGE_WRITE", "B"));
MB_LOG_DECL_STR(g_mb_log_evt_hole_read, MB_LOG_NAME("HOLE_READ", "C"));
MB_LOG_DECL_STR(g_mb_log_evt_hole_write, MB_LOG_NAME("HOLE_WRITE", "D"));
MB_LOG_DECL_STR(g_mb_log_evt_access_denied_read, MB_LOG_NAME("ACCESS_DENIED_READ", "E"));
MB_LOG_DECL_STR(g_mb_log_evt_access_denied_write, MB_LOG_NAME("ACCESS_DENIED_WRITE", "F"));
MB_LOG_DECL_STR(g_mb_log_evt_partial_read, MB_LOG_NAME("PARTIAL_READ", "G"));
MB_LOG_DECL_STR(g_mb_log_evt_partial_write_skip, MB_LOG_NAME("PARTIAL_WRITE_SKIP", "H"));
MB_LOG_DECL_STR(g_mb_log_evt_partial_write_exc, MB_LOG_NAME("PARTIAL_WRITE_EXC", "I"));
MB_LOG_DECL_STR(g_mb_log_evt_crc_error, MB_LOG_NAME("CRC_ERROR", "J"));
MB_LOG_DECL_STR(g_mb_log_evt_invalid_length, MB_LOG_NAME("INVALID_LENGTH", "K"));
MB_LOG_DECL_STR(g_mb_log_evt_wrong_address, MB_LOG_NAME("WRONG_ADDRESS", "L"));
MB_LOG_DECL_STR(g_mb_log_evt_unsupported_fc, MB_LOG_NAME("UNSUPPORTED_FC", "M"));
MB_LOG_DECL_STR(g_mb_log_evt_malformed_mbap, MB_LOG_NAME("MALFORMED_MBAP", "N"));
MB_LOG_DECL_STR(g_mb_log_evt_callback_getter_error, MB_LOG_NAME("CALLBACK_GETTER_ERROR", "O"));
MB_LOG_DECL_STR(g_mb_log_evt_callback_setter_error, MB_LOG_NAME("CALLBACK_SETTER_ERROR", "P"));
MB_LOG_DECL_STR(g_mb_log_evt_map_build_failed, MB_LOG_NAME("MAP_BUILD_FAILED", "Q"));
MB_LOG_DECL_STR(g_mb_log_evt_map_bound, MB_LOG_NAME("MAP_BOUND", "R"));
MB_LOG_DECL_STR(g_mb_log_evt_access_level_changed, MB_LOG_NAME("ACCESS_LEVEL_CHANGED", "S"));
MB_LOG_DECL_STR(g_mb_log_evt_protocol_mode_changed, MB_LOG_NAME("PROTOCOL_MODE_CHANGED", "T"));
MB_LOG_DECL_STR(g_mb_log_evt_req_rx, MB_LOG_NAME("REQ_RX", "U"));
MB_LOG_DECL_STR(g_mb_log_evt_resp_tx, MB_LOG_NAME("RESP_TX", "V"));
MB_LOG_DECL_STR(g_mb_log_evt_read_req, MB_LOG_NAME("READ_REQ", "W"));
MB_LOG_DECL_STR(g_mb_log_evt_write_req, MB_LOG_NAME("WRITE_REQ", "X"));
MB_LOG_DECL_STR(g_mb_log_evt_bus_rx, MB_LOG_NAME("BUS_RX", "Z"));
#if defined(MB_FEATURE_SERVICE_STATE)
MB_LOG_DECL_STR(g_mb_log_evt_service_state, MB_LOG_NAME("SERVICE_STATE", "Y"));
#endif
MB_LOG_DECL_STR(g_mb_log_evt_unknown, MB_LOG_NAME("UNKNOWN", "~"));

MB_LOG_DECL_STR(g_mb_log_key_fc, MB_LOG_NAME("fc", "a"));
MB_LOG_DECL_STR(g_mb_log_key_addr, MB_LOG_NAME("addr", "b"));
MB_LOG_DECL_STR(g_mb_log_key_qty, MB_LOG_NAME("qty", "c"));
MB_LOG_DECL_STR(g_mb_log_key_crc, MB_LOG_NAME("crc", "d"));
MB_LOG_DECL_STR(g_mb_log_key_frame_len, MB_LOG_NAME("frame_len", "e"));
MB_LOG_DECL_STR(g_mb_log_key_recv_addr, MB_LOG_NAME("recv_addr", "f"));
MB_LOG_DECL_STR(g_mb_log_key_expected_addr, MB_LOG_NAME("expected_addr", "g"));
MB_LOG_DECL_STR(g_mb_log_key_protocol_id, MB_LOG_NAME("protocol_id", "h"));
MB_LOG_DECL_STR(g_mb_log_key_mbap_len, MB_LOG_NAME("mbap_len", "i"));
MB_LOG_DECL_STR(g_mb_log_key_actual_len, MB_LOG_NAME("actual_len", "j"));
MB_LOG_DECL_STR(g_mb_log_key_hole_addr, MB_LOG_NAME("hole_addr", "k"));
MB_LOG_DECL_STR(g_mb_log_key_hole_qty, MB_LOG_NAME("hole_qty", "l"));
MB_LOG_DECL_STR(g_mb_log_key_reason, MB_LOG_NAME("reason", "m"));
MB_LOG_DECL_STR(g_mb_log_key_index, MB_LOG_NAME("index", "n"));
MB_LOG_DECL_STR(g_mb_log_key_table, MB_LOG_NAME("table", "o"));
MB_LOG_DECL_STR(g_mb_log_key_required, MB_LOG_NAME("required", "p"));
MB_LOG_DECL_STR(g_mb_log_key_available, MB_LOG_NAME("available", "q"));
MB_LOG_DECL_STR(g_mb_log_key_items, MB_LOG_NAME("items", "r"));
MB_LOG_DECL_STR(g_mb_log_key_kind, MB_LOG_NAME("kind", "s"));
MB_LOG_DECL_STR(g_mb_log_key_old, MB_LOG_NAME("old", "t"));
MB_LOG_DECL_STR(g_mb_log_key_new, MB_LOG_NAME("new", "u"));
MB_LOG_DECL_STR(g_mb_log_key_mode, MB_LOG_NAME("mode", "v"));
MB_LOG_DECL_STR(g_mb_log_key_unit, MB_LOG_NAME("unit", "w"));

MB_LOG_DECL_STR(g_mb_log_mode_rtu, MB_LOG_NAME("rtu", "!"));
MB_LOG_DECL_STR(g_mb_log_mode_tcp, MB_LOG_NAME("tcp", "#"));
MB_LOG_DECL_STR(g_mb_log_kind_read, MB_LOG_NAME("read", "$"));
MB_LOG_DECL_STR(g_mb_log_kind_write, MB_LOG_NAME("write", "%"));
MB_LOG_DECL_STR(g_mb_log_table_coils, MB_LOG_NAME("coils", "&"));
MB_LOG_DECL_STR(g_mb_log_table_discrete_inputs, MB_LOG_NAME("di", "("));
MB_LOG_DECL_STR(g_mb_log_table_holding, MB_LOG_NAME("holding", ")"));
MB_LOG_DECL_STR(g_mb_log_table_input, MB_LOG_NAME("input", "*"));
MB_LOG_DECL_STR(g_mb_log_table_unknown, MB_LOG_NAME("unknown", "+"));

MB_LOG_DECL_STR(g_mb_log_reason_reg_addr_overflow, MB_LOG_NAME("reg_ovf", ","));
MB_LOG_DECL_STR(g_mb_log_reason_reg_overlap, MB_LOG_NAME("reg_order", "-"));
MB_LOG_DECL_STR(g_mb_log_reason_bit_addr_overflow, MB_LOG_NAME("bit_ovf", "."));
MB_LOG_DECL_STR(g_mb_log_reason_bit_overlap, MB_LOG_NAME("bit_order", "/"));
MB_LOG_DECL_STR(g_mb_log_reason_table_validation_failed, MB_LOG_NAME("tbl", ":"));
MB_LOG_DECL_STR(g_mb_log_reason_work_buffer_too_small, MB_LOG_NAME("work_buf", ";"));
MB_LOG_DECL_STR(g_mb_log_reason_post_handlers, MB_LOG_NAME("post_hdl", "<"));
MB_LOG_DECL_STR(g_mb_log_reason_post_regs, MB_LOG_NAME("post_reg", ">"));
MB_LOG_DECL_STR(g_mb_log_reason_post_coils, MB_LOG_NAME("post_coil", "?"));

MB_LOG_DECL_STR(g_mb_log_area_hval, MB_LOG_NAME("hval", "@"));
MB_LOG_DECL_STR(g_mb_log_area_hacc, MB_LOG_NAME("hacc", "^"));
MB_LOG_DECL_STR(g_mb_log_area_iacc, MB_LOG_NAME("iacc", "_"));
MB_LOG_DECL_STR(g_mb_log_area_cval, MB_LOG_NAME("cval", "{"));
MB_LOG_DECL_STR(g_mb_log_area_cacc, MB_LOG_NAME("cacc", "|"));
MB_LOG_DECL_STR(g_mb_log_area_dacc, MB_LOG_NAME("dacc", "}"));
MB_LOG_DECL_STR(g_mb_log_key_status, MB_LOG_NAME("status", "x"));

#undef MB_LOG_NAME

static inline void mb_log_write_char(MbLogWriteCharFn write_char, void* ctx, char c)
{
    if (write_char) {
        write_char(ctx, c);
    }
}

static inline char mb_log_read_const_char(const char* s, uint16_t index)
{
#if MB_ON_AVR
    return (char)pgm_read_byte(&s[index]);
#else
    return s[index];
#endif
}

static inline void mb_log_write_str(MbLogWriteCharFn write_char, void* ctx, const char* s)
{
    uint16_t i = 0u;

    if (!write_char || !s) {
        return;
    }
    for (;;) {
        char c = mb_log_read_const_char(s, i++);
        if (c == '\0') {
            break;
        }
        write_char(ctx, c);
    }
}

static inline void mb_log_write_u32_dec(MbLogWriteCharFn write_char, void* ctx, uint32_t value)
{
    char buf[10];
    unsigned i = 0u;

    if (!write_char) {
        return;
    }
    if (value == 0u) {
        write_char(ctx, '0');
        return;
    }

    while (value != 0u && i < (unsigned)sizeof(buf)) {
        buf[i++] = (char)('0' + (value % 10u));
        value /= 10u;
    }
    while (i > 0u) {
        write_char(ctx, buf[--i]);
    }
}

static inline void mb_log_write_u32_hex(MbLogWriteCharFn write_char, void* ctx, uint32_t value)
{
    int shift;

    if (!write_char) {
        return;
    }

    write_char(ctx, '0');
    write_char(ctx, 'x');
    for (shift = 28; shift >= 0; shift -= 4) {
        uint8_t nibble = (uint8_t)((value >> shift) & 0x0Fu);
        char out = (char)((nibble < 10u)
                          ? ((int)'0' + (int)nibble)
                          : ((int)'A' + (int)(nibble - 10u)));
        write_char(ctx, out);
    }
}

static inline void mb_log_write_kv_prefix(MbLogWriteCharFn write_char, void* ctx, const char* key)
{
    write_char(ctx, ' ');
    mb_log_write_str(write_char, ctx, key);
    write_char(ctx, '=');
}

static inline void mb_log_write_kv_dec(MbLogWriteCharFn write_char, void* ctx, const char* key, uint32_t value)
{
    mb_log_write_kv_prefix(write_char, ctx, key);
    mb_log_write_u32_dec(write_char, ctx, value);
}

static inline void mb_log_write_kv_hex(MbLogWriteCharFn write_char, void* ctx, const char* key, uint32_t value)
{
    mb_log_write_kv_prefix(write_char, ctx, key);
    mb_log_write_u32_hex(write_char, ctx, value);
}

static inline void mb_log_write_kv_str(MbLogWriteCharFn write_char, void* ctx, const char* key, const char* value)
{
    mb_log_write_kv_prefix(write_char, ctx, key);
    mb_log_write_str(write_char, ctx, value);
}

static inline const char* mb_log_level_name(unsigned level)
{
    return (level == MB_LOG_LVL_ERROR) ? g_mb_log_lvl_e :
           (level == MB_LOG_LVL_WARN) ? g_mb_log_lvl_w :
           (level == MB_LOG_LVL_BUS) ? g_mb_log_lvl_b :
           (level == MB_LOG_LVL_TRACE) ? g_mb_log_lvl_t :
           (level == MB_LOG_LVL_DEBUG) ? g_mb_log_lvl_d : g_mb_log_lvl_i;
}

static inline const char* mb_log_event_name(MB_LogEventId id)
{
    switch (id) {
        case MB_EVT_OUTER_RANGE_READ:         return g_mb_log_evt_outer_range_read;
        case MB_EVT_OUTER_RANGE_WRITE:        return g_mb_log_evt_outer_range_write;
        case MB_EVT_HOLE_READ:                return g_mb_log_evt_hole_read;
        case MB_EVT_HOLE_WRITE:               return g_mb_log_evt_hole_write;
        case MB_EVT_ACCESS_DENIED_READ:       return g_mb_log_evt_access_denied_read;
        case MB_EVT_ACCESS_DENIED_WRITE:      return g_mb_log_evt_access_denied_write;
        case MB_EVT_PARTIAL_READ:             return g_mb_log_evt_partial_read;
        case MB_EVT_PARTIAL_WRITE_SKIP:       return g_mb_log_evt_partial_write_skip;
        case MB_EVT_PARTIAL_WRITE_EXC:        return g_mb_log_evt_partial_write_exc;
        case MB_EVT_CRC_ERROR:                return g_mb_log_evt_crc_error;
        case MB_EVT_INVALID_LENGTH:           return g_mb_log_evt_invalid_length;
        case MB_EVT_WRONG_ADDRESS:            return g_mb_log_evt_wrong_address;
        case MB_EVT_UNSUPPORTED_FC:           return g_mb_log_evt_unsupported_fc;
        case MB_EVT_MALFORMED_MBAP:           return g_mb_log_evt_malformed_mbap;
        case MB_EVT_CALLBACK_GETTER_ERROR:    return g_mb_log_evt_callback_getter_error;
        case MB_EVT_CALLBACK_SETTER_ERROR:    return g_mb_log_evt_callback_setter_error;
        case MB_EVT_MAP_BUILD_FAILED:         return g_mb_log_evt_map_build_failed;
        case MB_EVT_MAP_BOUND:                return g_mb_log_evt_map_bound;
        case MB_EVT_ACCESS_LEVEL_CHANGED:     return g_mb_log_evt_access_level_changed;
        case MB_EVT_PROTOCOL_MODE_CHANGED:    return g_mb_log_evt_protocol_mode_changed;
        case MB_EVT_REQ_RX:                   return g_mb_log_evt_req_rx;
        case MB_EVT_RESP_TX:                  return g_mb_log_evt_resp_tx;
        case MB_EVT_READ_REQ:                 return g_mb_log_evt_read_req;
        case MB_EVT_WRITE_REQ:                return g_mb_log_evt_write_req;
        case MB_EVT_BUS_RX:                   return g_mb_log_evt_bus_rx;
#if defined(MB_FEATURE_SERVICE_STATE)
        case MB_EVT_SERVICE_STATE:            return g_mb_log_evt_service_state;
#endif
        default:                              return g_mb_log_evt_unknown;
    }
}

static inline const char* mb_log_mode_name(uint8_t protocol_mode)
{
    return (protocol_mode == 1u) ? g_mb_log_mode_tcp : g_mb_log_mode_rtu;
}

static inline const char* mb_log_access_kind_name(uint16_t access_kind)
{
    return (access_kind == 0u) ? g_mb_log_kind_read : g_mb_log_kind_write;
}

static inline const char* mb_log_table_name(uint32_t table_id)
{
    switch (table_id) {
        case 1u: return g_mb_log_table_coils;
        case 2u: return g_mb_log_table_discrete_inputs;
        case 3u: return g_mb_log_table_holding;
        case 4u: return g_mb_log_table_input;
        default: return g_mb_log_table_unknown;
    }
}

static inline const char* mb_log_map_area_name(uint32_t area_id)
{
    switch (area_id) {
        case 1u:  return g_mb_log_table_coils;
        case 2u:  return g_mb_log_table_discrete_inputs;
        case 3u:  return g_mb_log_table_holding;
        case 4u:  return g_mb_log_table_input;
        case 5u:  return g_mb_log_area_hval;
        case 6u:  return g_mb_log_area_hacc;
        case 7u:  return g_mb_log_area_iacc;
        case 8u:  return g_mb_log_area_cval;
        case 9u:  return g_mb_log_area_cacc;
        case 10u: return g_mb_log_area_dacc;
        default:  return g_mb_log_table_unknown;
    }
}

static inline void mb_log_write_common_range(MbLogWriteCharFn write_char, void* ctx, const MbLogRecord* rec)
{
    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_fc, (uint32_t)rec->function_code);
    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_addr, (uint32_t)rec->address);
    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_qty, (uint32_t)rec->quantity);
}

static inline void mb_log_write_event_payload(MbLogWriteCharFn write_char, void* ctx, const MbLogRecord* rec)
{
    if (!rec) {
        return;
    }

    switch (rec->id) {
        case MB_EVT_CRC_ERROR:
            mb_log_write_kv_hex(write_char, ctx, g_mb_log_key_crc, rec->detail0);
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_frame_len, (uint32_t)rec->frame_length);
            break;
        case MB_EVT_INVALID_LENGTH:
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_frame_len, rec->detail0);
            break;
        case MB_EVT_WRONG_ADDRESS:
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_recv_addr, rec->detail0);
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_expected_addr, rec->detail1);
            break;
        case MB_EVT_UNSUPPORTED_FC:
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_fc, rec->detail0);
            break;
        case MB_EVT_MALFORMED_MBAP:
            if (rec->detail1 == 0u) {
                mb_log_write_kv_hex(write_char, ctx, g_mb_log_key_protocol_id, rec->detail0);
            } else {
                mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_mbap_len, rec->detail0);
                mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_actual_len, rec->detail1);
            }
            break;
        case MB_EVT_OUTER_RANGE_READ:
        case MB_EVT_OUTER_RANGE_WRITE:
        case MB_EVT_ACCESS_DENIED_READ:
        case MB_EVT_ACCESS_DENIED_WRITE:
        case MB_EVT_PARTIAL_READ:
        case MB_EVT_PARTIAL_WRITE_SKIP:
        case MB_EVT_PARTIAL_WRITE_EXC:
        case MB_EVT_CALLBACK_GETTER_ERROR:
        case MB_EVT_CALLBACK_SETTER_ERROR:
        case MB_EVT_READ_REQ:
        case MB_EVT_WRITE_REQ:
            mb_log_write_common_range(write_char, ctx, rec);
            break;
        case MB_EVT_HOLE_READ:
        case MB_EVT_HOLE_WRITE:
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_fc, (uint32_t)rec->function_code);
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_hole_addr, (uint32_t)rec->address);
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_hole_qty, (uint32_t)rec->quantity);
            break;
        case MB_EVT_MAP_BUILD_FAILED:
            switch (rec->detail0) {
                case 1u:
                    mb_log_write_kv_str(write_char, ctx, g_mb_log_key_reason, g_mb_log_reason_reg_addr_overflow);
                    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_index, rec->detail1);
                    break;
                case 2u:
                    mb_log_write_kv_str(write_char, ctx, g_mb_log_key_reason, g_mb_log_reason_reg_overlap);
                    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_index, rec->detail1);
                    break;
                case 3u:
                    mb_log_write_kv_str(write_char, ctx, g_mb_log_key_reason, g_mb_log_reason_bit_addr_overflow);
                    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_index, rec->detail1);
                    break;
                case 4u:
                    mb_log_write_kv_str(write_char, ctx, g_mb_log_key_reason, g_mb_log_reason_bit_overlap);
                    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_index, rec->detail1);
                    break;
                case 10u:
                    mb_log_write_kv_str(write_char, ctx, g_mb_log_key_reason, g_mb_log_reason_table_validation_failed);
                    mb_log_write_kv_str(write_char, ctx, g_mb_log_key_table, mb_log_map_area_name(rec->detail1));
                    break;
                case 11u:
                    mb_log_write_kv_str(write_char, ctx, g_mb_log_key_reason, g_mb_log_reason_post_handlers);
                    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_status, rec->detail1);
                    break;
                case 12u:
                    mb_log_write_kv_str(write_char, ctx, g_mb_log_key_reason, g_mb_log_reason_post_regs);
                    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_status, rec->detail1);
                    break;
                case 13u:
                    mb_log_write_kv_str(write_char, ctx, g_mb_log_key_reason, g_mb_log_reason_post_coils);
                    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_status, rec->detail1);
                    break;
                default:
                    mb_log_write_kv_str(write_char, ctx, g_mb_log_key_reason, g_mb_log_reason_work_buffer_too_small);
                    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_required, rec->detail0);
                    mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_available, rec->detail1);
                    break;
            }
            break;
        case MB_EVT_MAP_BOUND:
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_items, rec->detail0);
            break;
        case MB_EVT_ACCESS_LEVEL_CHANGED:
            mb_log_write_kv_str(write_char, ctx, g_mb_log_key_kind, mb_log_access_kind_name(rec->address));
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_old, rec->detail0);
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_new, rec->detail1);
            break;
        case MB_EVT_PROTOCOL_MODE_CHANGED:
            mb_log_write_kv_str(write_char, ctx, g_mb_log_key_old, mb_log_mode_name((uint8_t)rec->detail0));
            mb_log_write_kv_str(write_char, ctx, g_mb_log_key_new, mb_log_mode_name((uint8_t)rec->detail1));
            break;
#if defined(MB_FEATURE_SERVICE_STATE)
        case MB_EVT_SERVICE_STATE:
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_fc, (uint32_t)rec->function_code);
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_status, rec->detail0);
            break;
#endif
        case MB_EVT_REQ_RX:
        case MB_EVT_RESP_TX:
        case MB_EVT_BUS_RX:
            mb_log_write_kv_str(write_char, ctx, g_mb_log_key_mode, mb_log_mode_name(rec->protocol_mode));
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_unit, (uint32_t)rec->slave_or_unit);
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_fc, (uint32_t)rec->function_code);
            mb_log_write_kv_dec(write_char, ctx, g_mb_log_key_frame_len, (uint32_t)rec->frame_length);
            break;
        default:
            break;
    }
}

static inline void mbLogFormatRecord(const MbLogRecord* rec, MbLogWriteCharFn write_char, void* ctx)
{
    if (!rec || !write_char) {
        return;
    }

    mb_log_write_char(write_char, ctx, '[');
    mb_log_write_str(write_char, ctx, mb_log_level_name(rec->level));
    mb_log_write_char(write_char, ctx, ']');
    mb_log_write_char(write_char, ctx, ' ');
    mb_log_write_str(write_char, ctx, mb_log_event_name(rec->id));
    mb_log_write_event_payload(write_char, ctx, rec);
    mb_log_write_char(write_char, ctx, '\n');
}
