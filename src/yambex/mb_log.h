#pragma once

#include <stdint.h>
#include "mb_config.h"
#include "mb_config_validate.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Event IDs must remain stable once published. Existing values are preserved. */
typedef enum
{
    MB_EVT_OUTER_RANGE_READ = 1,
    MB_EVT_OUTER_RANGE_WRITE,

    MB_EVT_HOLE_READ,
    MB_EVT_HOLE_WRITE,

    MB_EVT_ACCESS_DENIED_READ,
    MB_EVT_ACCESS_DENIED_WRITE,

    MB_EVT_PARTIAL_READ,
    MB_EVT_PARTIAL_WRITE_SKIP,
    MB_EVT_PARTIAL_WRITE_EXC,

    MB_EVT_CRC_ERROR,
    MB_EVT_INVALID_LENGTH,
    MB_EVT_WRONG_ADDRESS,
    MB_EVT_UNSUPPORTED_FC,
    MB_EVT_MALFORMED_MBAP,
    MB_EVT_CALLBACK_GETTER_ERROR,
    MB_EVT_CALLBACK_SETTER_ERROR,
    MB_EVT_MAP_BUILD_FAILED,
    MB_EVT_MAP_BOUND,
    MB_EVT_ACCESS_LEVEL_CHANGED,
    MB_EVT_PROTOCOL_MODE_CHANGED,
    MB_EVT_REQ_RX,
    MB_EVT_RESP_TX,
    MB_EVT_READ_REQ,
    MB_EVT_WRITE_REQ,
    MB_EVT_SERVICE_STATE,
    MB_EVT_BUS_RX
} MB_LogEventId;

/* Direction hint for logging sinks. */
#define MB_LOG_DIR_NONE     0u
#define MB_LOG_DIR_RX       1u
#define MB_LOG_DIR_TX       2u
#define MB_LOG_DIR_INTERNAL 3u

typedef struct MbLogRecord {
    unsigned level;
    MB_LogEventId id;
    uint8_t protocol_mode;
    uint8_t direction;
    uint8_t slave_or_unit;
    uint8_t function_code;
    uint16_t address;
    uint16_t quantity;
    const uint8_t* frame;
    uint16_t frame_length;
    uint32_t detail0;
    uint32_t detail1;
} MbLogRecord;

#if defined(MB_LOG_ENABLE)
#define MB_LOG_COMPILE_ANY 1
#else
#define MB_LOG_COMPILE_ANY 0
#endif

#if MB_LOG_COMPILE_ANY && (MB_LOG_LEVEL_MAX >= MB_LOG_LVL_ERROR)
#define MB_LOG_COMPILE_ERROR 1
#else
#define MB_LOG_COMPILE_ERROR 0
#endif

#if MB_LOG_COMPILE_ANY && (MB_LOG_LEVEL_MAX >= MB_LOG_LVL_WARN)
#define MB_LOG_COMPILE_WARN 1
#else
#define MB_LOG_COMPILE_WARN 0
#endif

#if MB_LOG_COMPILE_ANY && (MB_LOG_LEVEL_MAX >= MB_LOG_LVL_INFO)
#define MB_LOG_COMPILE_INFO 1
#else
#define MB_LOG_COMPILE_INFO 0
#endif

#if MB_LOG_COMPILE_ANY && (MB_LOG_LEVEL_MAX >= MB_LOG_LVL_DEBUG)
#define MB_LOG_COMPILE_DEBUG 1
#else
#define MB_LOG_COMPILE_DEBUG 0
#endif

#if MB_LOG_COMPILE_ANY && (MB_LOG_LEVEL_MAX >= MB_LOG_LVL_TRACE)
#define MB_LOG_COMPILE_TRACE 1
#else
#define MB_LOG_COMPILE_TRACE 0
#endif

#if MB_LOG_COMPILE_ANY && (MB_LOG_LEVEL_MAX >= MB_LOG_LVL_BUS)
#define MB_LOG_COMPILE_BUS 1
#else
#define MB_LOG_COMPILE_BUS 0
#endif

#if MB_LOG_COMPILE_ERROR || MB_LOG_COMPILE_WARN || MB_LOG_COMPILE_INFO || MB_LOG_COMPILE_DEBUG || MB_LOG_COMPILE_TRACE || MB_LOG_COMPILE_BUS
#define MB_LOG_COMPILE_ACTIVE 1
#else
#define MB_LOG_COMPILE_ACTIVE 0
#endif

/* Disabled log calls collapse to a no-op expression and are removed by the compiler. */
#define MB_LOG_NOOP(...) ((void)0)

/* Logging sink implemented by the application.
 * The frame pointer, when non-NULL, points into the current request/response
 * buffer and is valid only during the callback. Copy it if persistence is needed.
 */
#if MB_LOG_COMPILE_ACTIVE
void MB_LogRecord(const MbLogRecord* rec);
#endif

#if MB_LOG_COMPILE_ACTIVE
static inline void mbLogEmitRaw(unsigned level,
                                MB_LogEventId id,
                                uint8_t protocol_mode,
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
    MbLogRecord rec;

    if ((unsigned)level > (unsigned)MB_LOG_LEVEL_MAX) {
        return;
    }

    rec.level = level;
    rec.id = id;
    rec.protocol_mode = protocol_mode;
    rec.direction = direction;
    rec.slave_or_unit = slave_or_unit;
    rec.function_code = function_code;
    rec.address = address;
    rec.quantity = quantity;
    rec.frame = frame;
    rec.frame_length = frame_length;
    rec.detail0 = detail0;
    rec.detail1 = detail1;
    MB_LogRecord(&rec);
}

#define MB_LOG_EVT(level, id, protocol_mode, direction, slave_or_unit, function_code, address, quantity, frame, frame_length, detail0, detail1) \
    do { \
        mbLogEmitRaw((unsigned)(level), (id), (uint8_t)(protocol_mode), (uint8_t)(direction), (uint8_t)(slave_or_unit), \
                     (uint8_t)(function_code), (uint16_t)(address), (uint16_t)(quantity), (frame), (uint16_t)(frame_length), \
                     (uint32_t)(detail0), (uint32_t)(detail1)); \
    } while (0)
#else
static inline void mbLogEmitRaw(unsigned level,
                                MB_LogEventId id,
                                uint8_t protocol_mode,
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
    (void)level;
    (void)id;
    (void)protocol_mode;
    (void)direction;
    (void)slave_or_unit;
    (void)function_code;
    (void)address;
    (void)quantity;
    (void)frame;
    (void)frame_length;
    (void)detail0;
    (void)detail1;
}

#define MB_LOG_EVT(level, id, protocol_mode, direction, slave_or_unit, function_code, address, quantity, frame, frame_length, detail0, detail1) \
    do { \
        (void)(level); \
        (void)(id); \
        (void)(protocol_mode); \
        (void)(direction); \
        (void)(slave_or_unit); \
        (void)(function_code); \
        (void)(address); \
        (void)(quantity); \
        (void)(frame); \
        (void)(frame_length); \
        (void)(detail0); \
        (void)(detail1); \
    } while (0)
#endif

#ifdef __cplusplus
} /* extern "C" */
#endif
