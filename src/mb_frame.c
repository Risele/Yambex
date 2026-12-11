/*
 * Frame-level protocol primitives shared by the RTU/TCP core: CRC,
 * validation, incremental RTU checks, and response finalization.
 */

#include "yambex.h"
#include "yambex/mb_internal.h"
#include "yambex/mb_log.h"

#if defined(__AVR__) && defined(MB_CRC_LOOKUP_TABLE)
#include <avr/pgmspace.h>
#endif

#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
uint8_t mb_is_builtin_function_code(uint8_t fc)
{
    switch (fc) {
        case MB_FC_READ_COILS:
        case MB_FC_READ_DISCRETE_INPUTS:
        case MB_FC_READ_HOLDING_REGISTERS:
        case MB_FC_READ_INPUT_REGISTERS:
        case MB_FC_WRITE_SINGLE_COIL:
        case MB_FC_WRITE_SINGLE_REGISTER:
        case MB_FC_WRITE_MULTIPLE_COILS:
        case MB_FC_WRITE_MULTIPLE_REGISTERS:
            return 1u;
        default:
            return 0u;
    }
}
#endif

static uint8_t mb_is_enabled_builtin_function_code(uint8_t fc)
{
    switch (fc) {
#if !defined(MB_DISABLE_COILS)
        case MB_FC_READ_COILS:
        case MB_FC_WRITE_SINGLE_COIL:
        case MB_FC_WRITE_MULTIPLE_COILS:
            return 1u;
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
        case MB_FC_READ_DISCRETE_INPUTS:
            return 1u;
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
        case MB_FC_READ_HOLDING_REGISTERS:
        case MB_FC_WRITE_SINGLE_REGISTER:
        case MB_FC_WRITE_MULTIPLE_REGISTERS:
            return 1u;
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
        case MB_FC_READ_INPUT_REGISTERS:
            return 1u;
#endif
        default:
            return 0u;
    }
}

uint8_t mb_is_supported_function_code(const MbBase* mb, uint8_t fc)
{
    if (mb_is_enabled_builtin_function_code(fc)) {
        return 1u;
    }
#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
    return (uint8_t)((mb_find_custom_function(mb, fc, NULL) == 0) ? 1u : 0u);
#else
    (void)mb;
    return 0u;
#endif
}

static uint16_t mb_rtu_supported_request_min_frame_size(uint8_t fc)
{
    switch (fc) {
        case MB_FC_READ_COILS:
        case MB_FC_READ_DISCRETE_INPUTS:
        case MB_FC_READ_HOLDING_REGISTERS:
        case MB_FC_READ_INPUT_REGISTERS:
        case MB_FC_WRITE_SINGLE_COIL:
        case MB_FC_WRITE_SINGLE_REGISTER:
            return 8u; /* addr + fc + 4 fixed request bytes + crc(2) */
        case MB_FC_WRITE_MULTIPLE_COILS:
        case MB_FC_WRITE_MULTIPLE_REGISTERS:
            return 9u; /* addr + fc + 4 fixed request bytes + byte_count + crc(2) */
        default:
            return MB_MIN_RTU_FRAME_SIZE;
    }
}

#if MB_LOG_COMPILE_ERROR
static uint8_t mb_frame_is_tcp_mode(const MbBase* mb)
{
#if !defined(MB_ENABLE_TCP)
    (void)mb;
    return 0u;
#else
    return (mb && mb->protocol_mode == MB_MODE_TCP) ? 1u : 0u;
#endif
}

static uint8_t mb_frame_log_slave_or_unit(const MbBase* mb,
                                          const uint8_t* frame,
                                          uint16_t length)
{
    if (!frame || length == 0u) {
        return 0u;
    }
    if (mb_frame_is_tcp_mode(mb)) {
        return (length > 6u) ? frame[6] : 0u;
    }
    return frame[0];
}

static uint8_t mb_frame_log_function_code(const MbBase* mb,
                                          const uint8_t* frame,
                                          uint16_t length)
{
    if (!frame) {
        return 0u;
    }
    if (mb_frame_is_tcp_mode(mb)) {
        return (length > 7u) ? frame[7] : 0u;
    }
    return (length > 1u) ? frame[1] : 0u;
}

static void mb_log_validation_event(MbBase* mb,
                                    unsigned level,
                                    MB_LogEventId id,
                                    uint32_t detail0,
                                    uint32_t detail1)
{
    const uint8_t* frame = mb ? mb->request_buffer : NULL;
    uint16_t frame_length = mb ? mb->request_buffer_length : 0u;

    MB_LOG_EVT(level,
               id,
               mb_frame_is_tcp_mode(mb) ? MB_MODE_TCP : MB_MODE_RTU,
               MB_LOG_DIR_RX,
               mb_frame_log_slave_or_unit(mb, frame, frame_length),
               mb_frame_log_function_code(mb, frame, frame_length),
               0u,
               0u,
               frame,
               frame_length,
               detail0,
               detail1);
}
#else
#define mb_log_validation_event(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

static uint8_t mb_validation_reader_failed(MbBase* mb, MbValidationResult* result)
{
#if defined(MB_FEATURE_FRAME_READER)
    if (mb && result && mb->request_reader_failed) {
        result->status = MB_VAL_READER_ERROR;
        return 1u;
    }
#else
    (void)mb;
    (void)result;
#endif
    return 0u;
}

/* Keep the original six-source slave build when master is disabled. */
#if !defined(MB_FEATURE_MASTER) || !defined(MB_FEATURE_MASTER_RTU)
#include "yambex/mb_crc_impl.inc"
#endif

static uint16_t mb_calculate_request_crc(MbBase* mb)
{
    uint16_t crc = mbCrcInit();

    if (!mb) {
        return 1u;
    }

    for (uint16_t i = 0u; i < mb->request_buffer_length; i++) {
        int ok = 0;
        uint8_t byte = mb_req_read_u8(mb, i, &ok);
        if (!ok) {
            return 1u;
        }
        crc = mbCrcUpdate(crc, byte);
    }

    return crc;
}

MbValidationResult mbValidateRtuFrame(MbBase* mb)
{
    MbValidationResult result = {0};
    result.is_broadcast = 0;
    result.data_offset = 0;
    result.data_length = 0;

    if (mb->request_buffer_length < MB_MIN_RTU_FRAME_SIZE ||
        mb->request_buffer_length > MB_MAX_RTU_FRAME_SIZE) {
        result.status = MB_VAL_INVALID_LENGTH;
        MB_STATS_INC(mb, length_errors);
        mb_log_validation_event(mb,
                                MB_LOG_LVL_ERROR,
                                MB_EVT_INVALID_LENGTH,
                                (uint32_t)mb->request_buffer_length,
                                0u);
        return result;
    }

    {
        int ok_addr = 0;
        int ok_fc = 0;
        result.slave_address = mb_req_read_u8(mb, 0u, &ok_addr);
        result.function_code = mb_req_read_u8(mb, 1u, &ok_fc);
        if (!ok_addr || !ok_fc) {
            if (mb_validation_reader_failed(mb, &result)) {
                return result;
            }
            result.status = MB_VAL_INVALID_LENGTH;
            MB_STATS_INC(mb, length_errors);
            mb_log_validation_event(mb,
                                    MB_LOG_LVL_ERROR,
                                    MB_EVT_INVALID_LENGTH,
                                    (uint32_t)mb->request_buffer_length,
                                    0u);
            return result;
        }
    }

#if !defined(MB_DISABLE_BROADCAST)
    result.is_broadcast = (result.slave_address == MB_BROADCAST_ADDRESS);
#else
    result.is_broadcast = 0u;
#endif

    if (!mb_address_matches(mb, result.slave_address, 1u)) {
        result.status = MB_VAL_WRONG_ADDRESS;
        return result;
    }
#if defined(MB_FEATURE_MULTI_ADDRESS)
    mb->active_slave_address = result.slave_address;
#endif

    uint16_t crc = mb_calculate_request_crc(mb);
    if (mb_validation_reader_failed(mb, &result)) {
        return result;
    }
    if (crc != 0u) {
        result.status = MB_VAL_CRC_ERROR;
        MB_STATS_INC(mb, crc_errors);
        mb_log_validation_event(mb,
                                MB_LOG_LVL_ERROR,
                                MB_EVT_CRC_ERROR,
                                (uint32_t)crc,
                                0u);
        return result;
    }

    uint8_t fc = result.function_code;
    if (!mb_is_supported_function_code(mb, fc)) {
        result.status = MB_VAL_UNSUPPORTED_FC;
        MB_STATS_INC(mb, unsupported_fc_errors);
        mb_log_validation_event(mb,
                                MB_LOG_LVL_ERROR,
                                MB_EVT_UNSUPPORTED_FC,
                                (uint32_t)fc,
                                0u);
        return result;
    }

    result.status = MB_VAL_OK;
    result.data_offset = 2u;
    result.data_length = (uint16_t)(mb->request_buffer_length - 4u);
    return result;
}

#if defined(MB_ENABLE_TCP)
MbValidationResult mbValidateTcpFrame(MbBase* mb)
{
    MbValidationResult result = {0};
    result.is_broadcast = 0;
    result.data_offset = 8u;

    if (mb->request_buffer_length < MB_MIN_TCP_FRAME_SIZE ||
        mb->request_buffer_length > MB_MAX_TCP_FRAME_SIZE) {
        result.status = MB_VAL_INVALID_LENGTH;
        MB_STATS_INC(mb, length_errors);
        mb_log_validation_event(mb,
                                MB_LOG_LVL_ERROR,
                                MB_EVT_INVALID_LENGTH,
                                (uint32_t)mb->request_buffer_length,
                                0u);
        return result;
    }

    int ok = 0;
    uint16_t transaction_id = mb_req_read_u16(mb, 0u, &ok);
    if (!ok) {
        if (mb_validation_reader_failed(mb, &result)) {
            return result;
        }
        result.status = MB_VAL_INVALID_LENGTH;
        MB_STATS_INC(mb, length_errors);
        return result;
    }

    uint16_t protocol_id = mb_req_read_u16(mb, 2u, &ok);
    if (!ok) {
        if (mb_validation_reader_failed(mb, &result)) {
            return result;
        }
        result.status = MB_VAL_INVALID_LENGTH;
        MB_STATS_INC(mb, length_errors);
        return result;
    }
    if (protocol_id != 0x0000u) {
        result.status = MB_VAL_INVALID_LENGTH;
        MB_STATS_INC(mb, length_errors);
        mb_log_validation_event(mb,
                                MB_LOG_LVL_ERROR,
                                MB_EVT_MALFORMED_MBAP,
                                (uint32_t)protocol_id,
                                0u);
        return result;
    }

    uint16_t msg_length = mb_req_read_u16(mb, 4u, &ok);
    if (!ok) {
        if (mb_validation_reader_failed(mb, &result)) {
            return result;
        }
        result.status = MB_VAL_INVALID_LENGTH;
        MB_STATS_INC(mb, length_errors);
        return result;
    }
    if (msg_length != mb->request_buffer_length - 6u) {
        result.status = MB_VAL_INVALID_LENGTH;
        MB_STATS_INC(mb, length_errors);
        mb_log_validation_event(mb,
                                MB_LOG_LVL_ERROR,
                                MB_EVT_MALFORMED_MBAP,
                                (uint32_t)msg_length,
                                (uint32_t)(mb->request_buffer_length - 6u));
        return result;
    }

    uint8_t unit_id = mb_req_read_u8(mb, 6u, &ok);
    if (!ok) {
        if (mb_validation_reader_failed(mb, &result)) {
            return result;
        }
        result.status = MB_VAL_INVALID_LENGTH;
        MB_STATS_INC(mb, length_errors);
        return result;
    }

    result.function_code = mb_req_read_u8(mb, 7u, &ok);
    if (!ok) {
        if (mb_validation_reader_failed(mb, &result)) {
            return result;
        }
        result.status = MB_VAL_INVALID_LENGTH;
        MB_STATS_INC(mb, length_errors);
        return result;
    }

    result.is_broadcast = 0u;
    result.slave_address = unit_id;
    mb->tcp_transaction_id = transaction_id;
    mb->tcp_unit_id = unit_id;

    uint8_t fc = result.function_code;
    if (!mb_is_supported_function_code(mb, fc)) {
        result.status = MB_VAL_UNSUPPORTED_FC;
        MB_STATS_INC(mb, unsupported_fc_errors);
        mb_log_validation_event(mb,
                                MB_LOG_LVL_ERROR,
                                MB_EVT_UNSUPPORTED_FC,
                                (uint32_t)fc,
                                0u);
        return result;
    }

    result.data_length = (uint16_t)(mb->request_buffer_length - 8u);
    result.status = MB_VAL_OK;
    return result;
}
#endif

void mbRtuStreamCheckInit(MbRtuStreamCheck* check)
{
    if (!check) {
        return;
    }

    check->crc = mbCrcInit();
    check->len = 0u;
    check->unit_or_slave = 0u;
    check->function_code = 0u;
}

void mbRtuStreamCheckUpdate(MbRtuStreamCheck* check, uint8_t byte)
{
    if (!check) {
        return;
    }

    if (check->len == 0u) {
        check->unit_or_slave = byte;
    } else if (check->len == 1u) {
        check->function_code = byte;
    }

    check->crc = mbCrcUpdate(check->crc, byte);
    if (check->len < UINT16_MAX) {
        check->len++;
    }
}

MbRtuStreamResult mbRtuStreamCheckResult(const MbBase* mb,
                                         const MbRtuStreamCheck* check)
{
    MbRtuStreamResult result;
    result.status = MB_RTU_STREAM_NOT_READY;
    result.unit_or_slave = 0u;
    result.function_code = 0u;
    result.is_broadcast = 0u;
    result.validation_status = MB_VAL_INVALID_LENGTH;

    if (!mb || !check) {
        return result;
    }

    if (check->len >= 1u) {
        result.unit_or_slave = check->unit_or_slave;
    }
    if (check->len >= 2u) {
        result.function_code = check->function_code;
    }

    if (check->len < MB_MIN_RTU_FRAME_SIZE || check->len > MB_MAX_RTU_FRAME_SIZE) {
        return result;
    }

    if (mb_is_supported_function_code(mb, result.function_code) &&
        check->len < mb_rtu_supported_request_min_frame_size(result.function_code)) {
        return result;
    }

    if (!mbRtuCrcIsComplete(check->crc)) {
        result.status = MB_RTU_STREAM_INVALID;
        result.validation_status = MB_VAL_CRC_ERROR;
        return result;
    }

#if !defined(MB_DISABLE_BROADCAST)
    result.is_broadcast = (uint8_t)((result.unit_or_slave == MB_BROADCAST_ADDRESS) ? 1u : 0u);
#else
    result.is_broadcast = 0u;
#endif
    if (!mb_address_matches(mb, result.unit_or_slave, 1u)) {
        result.status = MB_RTU_STREAM_NOT_FOR_US;
        result.validation_status = MB_VAL_WRONG_ADDRESS;
        return result;
    }

    if (!mb_is_supported_function_code(mb, result.function_code)) {
        result.validation_status = MB_VAL_UNSUPPORTED_FC;
    } else {
        result.validation_status = MB_VAL_OK;
    }
    result.status = MB_RTU_STREAM_PROCESSABLE;
    return result;
}

int8_t mb_build_rtu_response(MbBase* mb)
{
    if (mb->output_buffer_length < 2u ||
        mb->output_buffer_length > MB_MAX_RTU_FRAME_SIZE - 2u ||
        (uint32_t)mb->output_buffer_length + 2u > mb->output_buffer_size) {
        return -1;
    }

    uint16_t crc = mbCalculateCrc(mb->output_buffer, mb->output_buffer_length);
    mb->output_buffer[mb->output_buffer_length] = (uint8_t)(crc & 0xFFu);
    mb->output_buffer[mb->output_buffer_length + 1u] = (uint8_t)((crc >> 8) & 0xFFu);
    mb->output_buffer_length += 2u;

    return 0;
}

#if defined(MB_ENABLE_TCP)
int8_t mb_build_tcp_response(MbBase* mb)
{
    if (mb->output_buffer_length < MB_MIN_TCP_FRAME_SIZE ||
        mb->output_buffer_length > MB_MAX_TCP_FRAME_SIZE) {
        return -1;
    }

    if (mb->output_buffer_length > mb->output_buffer_size) {
        return -1;
    }

    uint16_t message_length = (uint16_t)(mb->output_buffer_length - 6u);

    mb->output_buffer[0] = (uint8_t)((mb->tcp_transaction_id >> 8) & 0xFFu);
    mb->output_buffer[1] = (uint8_t)(mb->tcp_transaction_id & 0xFFu);
    mb->output_buffer[2] = 0x00u;
    mb->output_buffer[3] = 0x00u;
    mb->output_buffer[4] = (uint8_t)((message_length >> 8) & 0xFFu);
    mb->output_buffer[5] = (uint8_t)(message_length & 0xFFu);
    mb->output_buffer[6] = mb->tcp_unit_id;

    return 0;
}
#endif
