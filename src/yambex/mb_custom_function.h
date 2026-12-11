#ifndef YAMBEX_MB_CUSTOM_FUNCTION_H
#define YAMBEX_MB_CUSTOM_FUNCTION_H

#include <stdint.h>

typedef struct MbBase MbBase;

#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)

/* The handler context is intentionally opaque. Request and response bytes are
 * available only through the checked accessors below. */
typedef struct MbCustomFunctionContext MbCustomFunctionContext;

typedef uint8_t (*MbCustomFunctionHandler)(MbCustomFunctionContext* request,
                                           void* ctx);

typedef uint8_t MbCustomFunctionFlags;
#define MB_CUSTOM_FUNCTION_ALLOW_BROADCAST ((MbCustomFunctionFlags)0x01u)
#define MB_CUSTOM_FUNCTION_WRITES_DATA     ((MbCustomFunctionFlags)0x02u)
#define MB_CUSTOM_FUNCTION_REQUEST_PAYLOAD_MAX 252u

typedef struct {
    uint8_t function_code;
    uint8_t min_request_length;
    uint8_t max_request_length;
    MbCustomFunctionFlags flags;
    MbCustomFunctionHandler handler;
    void* ctx;
} MbCustomFunctionItem;

#define MB_CUSTOM_FUNCTION_FC_VALUE(value_) \
    ((uint8_t)((uint32_t)(value_) + \
        (uint32_t)(0u * sizeof(char[((uint32_t)(value_) >= 1u && \
                                    (uint32_t)(value_) <= 127u) ? 1 : -1]))))
#define MB_CUSTOM_FUNCTION_LENGTH_VALUE(value_) \
    ((uint8_t)((uint32_t)(value_) + \
        (uint32_t)(0u * sizeof(char[((uint32_t)(value_) <= \
                                    MB_CUSTOM_FUNCTION_REQUEST_PAYLOAD_MAX) ? 1 : -1]))))

#define MB_CUSTOM_FUNCTION(function_code_, min_length_, max_length_, handler_, ctx_) \
    { MB_CUSTOM_FUNCTION_FC_VALUE(function_code_), \
      MB_CUSTOM_FUNCTION_LENGTH_VALUE(min_length_), \
      MB_CUSTOM_FUNCTION_LENGTH_VALUE(max_length_), \
      (MbCustomFunctionFlags)0u, (handler_), (ctx_) }

#define MB_CUSTOM_FUNCTION_BROADCAST(function_code_, min_length_, max_length_, handler_, ctx_) \
    { MB_CUSTOM_FUNCTION_FC_VALUE(function_code_), \
      MB_CUSTOM_FUNCTION_LENGTH_VALUE(min_length_), \
      MB_CUSTOM_FUNCTION_LENGTH_VALUE(max_length_), \
      MB_CUSTOM_FUNCTION_ALLOW_BROADCAST, (handler_), (ctx_) }

/* Bind an FC-sorted immutable table. Passing NULL, 0 unbinds it. A validation
 * failure leaves the previously bound table unchanged. */
int8_t mbBindCustomFunctions(MbBase* mb,
                             const MbCustomFunctionItem* items,
                             uint16_t count);

uint8_t mbCustomFunctionCode(const MbCustomFunctionContext* request);
uint8_t mbCustomIsBroadcast(const MbCustomFunctionContext* request);
uint16_t mbCustomRequestLength(const MbCustomFunctionContext* request);

/* Offsets are relative to the function-specific request payload, after FC. */
int8_t mbCustomRequestReadSpan(MbCustomFunctionContext* request,
                               uint16_t offset,
                               uint8_t* dst,
                               uint16_t length);
int8_t mbCustomRequestReadU8(MbCustomFunctionContext* request,
                             uint16_t offset,
                             uint8_t* value);
int8_t mbCustomRequestReadU16(MbCustomFunctionContext* request,
                              uint16_t offset,
                              uint16_t* value);

/* Begin the response phase. Request reads are rejected after this call. */
int8_t mbCustomResponseBegin(MbCustomFunctionContext* request);
int8_t mbCustomResponseWriteSpan(MbCustomFunctionContext* request,
                                 const uint8_t* src,
                                 uint16_t length);
int8_t mbCustomResponseWriteU8(MbCustomFunctionContext* request,
                               uint8_t value);
int8_t mbCustomResponseWriteU16(MbCustomFunctionContext* request,
                                uint16_t value);

#endif /* MB_FEATURE_CUSTOM_FUNCTIONS */

#endif /* YAMBEX_MB_CUSTOM_FUNCTION_H */
