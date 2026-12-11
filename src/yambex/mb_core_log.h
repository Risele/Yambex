#pragma once

#if MB_LOG_COMPILE_TRACE || MB_LOG_COMPILE_BUS || MB_LOG_COMPILE_DEBUG || \
    (MB_LOG_COMPILE_WARN && defined(MB_FEATURE_SERVICE_STATE)) || \
    (MB_LOG_COMPILE_INFO && defined(MB_FEATURE_ACCESS_CONTROL) && defined(MB_ENABLE_TCP))

static uint8_t mb_log_protocol_mode(const MbBase* mb)
{
    return mb_is_tcp_mode(mb) ? MB_MODE_TCP : MB_MODE_RTU;
}

static void mb_log_emit(MbBase* mb,
                        unsigned level,
                        MB_LogEventId id,
                        uint8_t direction,
                        uint8_t slave_or_unit,
                        uint8_t function_code,
                        uint16_t address,
                        uint16_t quantity,
                        const uint8_t* frame,
                        uint16_t frame_length,
                        uint32_t detail0,
                        uint32_t detail1)
{
    MB_LOG_EVT(level,
               id,
               mb_log_protocol_mode(mb),
               direction,
               slave_or_unit,
               function_code,
               address,
               quantity,
               frame,
               frame_length,
               detail0,
               detail1);
}

#if MB_LOG_COMPILE_DEBUG || MB_LOG_COMPILE_TRACE || MB_LOG_COMPILE_BUS
static uint8_t mb_log_frame_slave_or_unit(const MbBase* mb, const uint8_t* frame, uint16_t length)
{
    if (!frame || length == 0u) {
        return 0u;
    }
    if (mb_is_tcp_mode(mb)) {
        return (length > 6u) ? frame[6] : 0u;
    }
    return frame[0];
}
#endif

#if MB_LOG_COMPILE_TRACE || MB_LOG_COMPILE_BUS
static uint8_t mb_log_frame_function_code(const MbBase* mb, const uint8_t* frame, uint16_t length)
{
    if (!frame) {
        return 0u;
    }
    if (mb_is_tcp_mode(mb)) {
        return (length > 7u) ? frame[7] : 0u;
    }
    return (length > 1u) ? frame[1] : 0u;
}
#endif

#if (MB_LOG_COMPILE_WARN && defined(MB_FEATURE_SERVICE_STATE)) || \
    (MB_LOG_COMPILE_INFO && defined(MB_FEATURE_ACCESS_CONTROL) && defined(MB_ENABLE_TCP))
static uint8_t mb_log_current_slave_or_unit(const MbBase* mb)
{
    if (!mb) {
        return 0u;
    }
#if defined(MB_ENABLE_TCP)
    if (mb_is_tcp_mode(mb)) {
        return mb->tcp_unit_id;
    }
#endif
    return mb->slave_address;
}
#endif

#if MB_LOG_COMPILE_TRACE
static void mb_log_frame_event(MbBase* mb,
                               MB_LogEventId id,
                               uint8_t direction,
                               const uint8_t* frame,
                               uint16_t frame_length)
{
    mb_log_emit(mb,
                MB_LOG_LVL_TRACE,
                id,
                direction,
                mb_log_frame_slave_or_unit(mb, frame, frame_length),
                mb_log_frame_function_code(mb, frame, frame_length),
                0u,
                0u,
                frame,
                frame_length,
                0u,
                0u);
}
#else
#define mb_log_frame_event(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#if MB_LOG_COMPILE_BUS
static void mb_log_bus_frame_event(MbBase* mb,
                                   uint8_t direction,
                                   const uint8_t* frame,
                                   uint16_t frame_length)
{
    mb_log_emit(mb,
                MB_LOG_LVL_BUS,
                MB_EVT_BUS_RX,
                direction,
                mb_log_frame_slave_or_unit(mb, frame, frame_length),
                mb_log_frame_function_code(mb, frame, frame_length),
                0u,
                0u,
                frame,
                frame_length,
                0u,
                0u);
}
#else
#define mb_log_bus_frame_event(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#if MB_LOG_COMPILE_DEBUG
static void mb_log_request_event(MbBase* mb,
                                 uint8_t fc,
                                 uint16_t address,
                                 uint16_t quantity)
{
    MB_LogEventId id;

    if (!mb) {
        return;
    }

    switch (fc) {
        case MB_FC_READ_COILS:
        case MB_FC_READ_DISCRETE_INPUTS:
        case MB_FC_READ_HOLDING_REGISTERS:
        case MB_FC_READ_INPUT_REGISTERS:
            id = MB_EVT_READ_REQ;
            break;
        default:
            id = MB_EVT_WRITE_REQ;
            break;
    }

    mb_log_emit(mb,
                MB_LOG_LVL_DEBUG,
                id,
                MB_LOG_DIR_RX,
                mb_log_frame_slave_or_unit(mb, mb->request_buffer, mb->request_buffer_length),
                fc,
                address,
                quantity,
                mb->request_buffer,
                mb->request_buffer_length,
                0u,
                0u);
}
#else
#define mb_log_request_event(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#if MB_LOG_COMPILE_WARN && defined(MB_FEATURE_SERVICE_STATE)
static void mb_log_service_state(MbBase* mb, uint8_t fc, MbServiceState state)
{
    mb_log_emit(mb,
                MB_LOG_LVL_WARN,
                MB_EVT_SERVICE_STATE,
                MB_LOG_DIR_INTERNAL,
                mb_log_current_slave_or_unit(mb),
                fc,
                0u,
                0u,
                NULL,
                0u,
                (uint32_t)state,
                0u);
}
#else
#define mb_log_service_state(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#if MB_LOG_COMPILE_INFO && defined(MB_FEATURE_ACCESS_CONTROL) && defined(MB_ENABLE_TCP)
static void mb_log_protocol_mode_change(MbBase* mb, uint8_t old_mode, uint8_t new_mode)
{
    mb_log_emit(mb,
                MB_LOG_LVL_INFO,
                MB_EVT_PROTOCOL_MODE_CHANGED,
                MB_LOG_DIR_INTERNAL,
                mb_log_current_slave_or_unit(mb),
                0u,
                0u,
                0u,
                NULL,
                0u,
                (uint32_t)old_mode,
                (uint32_t)new_mode);
}
#else
#define mb_log_protocol_mode_change(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#else

#define mb_log_frame_event(...) MB_LOG_NOOP(__VA_ARGS__)
#define mb_log_bus_frame_event(...) MB_LOG_NOOP(__VA_ARGS__)
#define mb_log_request_event(...) MB_LOG_NOOP(__VA_ARGS__)
#define mb_log_policy_event(...) MB_LOG_NOOP(__VA_ARGS__)
#define mb_log_callback_event(...) MB_LOG_NOOP(__VA_ARGS__)
#define mb_log_service_state(...) MB_LOG_NOOP(__VA_ARGS__)
#define mb_log_protocol_mode_change(...) MB_LOG_NOOP(__VA_ARGS__)
#define mb_log_evt(...) MB_LOG_NOOP(__VA_ARGS__)

#endif
