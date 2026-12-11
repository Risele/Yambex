/*
 * yambex.c
 *
 * Portable Modbus RTU/TCP Slave Library Implementation
 * 
 * DESIGN NOTES:
 * =============
 * 
 * 1. CRC VALIDATION METHOD:
 *    Uses the "full-frame CRC sum == 0" method:
 *    - Calculate the Modbus RTU CRC-16 (reflected polynomial 0xA001) over the
 *      entire frame, including the received CRC bytes
 *    - If the result equals 0, the frame is valid
 *    - This is mathematically equivalent to "CRC over data == CRC field"
 *    - Reason: Simpler, fewer branches, standard Modbus practice
 * 
 * 2. ENDIANNESS INDEPENDENCE:
 *    All multi-byte operations use explicit byte access:
 *    - Registers: always stored as [HIGH_BYTE][LOW_BYTE] (big-endian)
 *    - CRC fields: always stored as [CRC_LO][CRC_HI]
 *    - No pointer casts, no platform-dependent byte order assumptions
 * 
 * 3. RE-ENTRANCY:
 *    Each MbBase instance is fully independent:
 *    - No shared global state
 *    - No static variables (except CRC lookup table)
 *    - Safe for concurrent processing (e.g., multiple ports under FreeRTOS)
 * 
 * 4. TABLE-DRIVEN DISPATCH:
 *    Request handlers resolve all application data through MbTableMap tables:
 *    - FC 1 uses MbCoilItem tables
 *    - FC 2 uses MbDiscreteInputItem tables
 *    - FC 3 uses MbHoldingRegItem tables
 *    - FC 4 uses MbInputRegItem tables
 *    - FC 5/15 write through MbCoilItem tables
 *    - FC 6/16 write through MbHoldingRegItem tables
 *    Per-item getter/setter callbacks remain available, but top-level manual
 *    callback dispatch is intentionally not part of this API.
 * 
 * 5. RESPONSE BUILDING ARCHITECTURE:
 *    Frame validation, handler execution, and response finalization are
 *    separated in the control flow.
 *
 *    Benefits:
 *    - Handlers focus on data logic, not protocol details
 *    - CRC/MBAP building is centralized and testable
 *    - Easier to add new protocols (e.g., TCP) without duplicating logic
 *    - Single send_func call per request (cleaner UART driver integration)
 */

#include "yambex.h"
#include "yambex/mb_internal.h"
#include "yambex/mb_endian.h"
#include "yambex/mb_log.h"
#include <string.h>
#include <assert.h>

#define MB_MIN_OUTPUT_BUFFER_SIZE 12u

static inline uint8_t mb_is_tcp_mode(const MbBase* mb);
#include "yambex/mb_core_log.h"

#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
struct MbCustomFunctionContext {
    MbBase* mb;
    uint16_t request_length;
    uint8_t function_code;
    uint8_t is_broadcast;
    uint8_t response_started;
    uint8_t failed;
};
#endif

#if defined(MB_FEATURE_STATS) && defined(MB_FEATURE_STATS_PER_FC)
/**
 * @brief Increments optional per-function-code statistics for validated requests.
 * @param mb Pointer to Modbus instance context.
 * @param fc Validated Modbus function code.
 */
static void mb_stats_inc_validated_fc(MbBase* mb, uint8_t fc)
{
    if (!mb) {
        return;
    }

    switch (fc) {
        case MB_FC_READ_COILS:
            mb->stats.fc1_requests++;
            break;
        case MB_FC_READ_DISCRETE_INPUTS:
            mb->stats.fc2_requests++;
            break;
        case MB_FC_READ_HOLDING_REGISTERS:
            mb->stats.fc3_requests++;
            break;
        case MB_FC_READ_INPUT_REGISTERS:
            mb->stats.fc4_requests++;
            break;
        case MB_FC_WRITE_SINGLE_COIL:
            mb->stats.fc5_requests++;
            break;
        case MB_FC_WRITE_SINGLE_REGISTER:
            mb->stats.fc6_requests++;
            break;
        case MB_FC_WRITE_MULTIPLE_COILS:
            mb->stats.fc15_requests++;
            break;
        case MB_FC_WRITE_MULTIPLE_REGISTERS:
            mb->stats.fc16_requests++;
            break;
        default:
            break;
    }
}
#endif

/**
 * @brief Returns non-zero when current protocol mode is TCP.
 * @param mb Pointer to Modbus instance context.
 * @return non-zero when current protocol mode is TCP.
 */
static inline uint8_t mb_is_tcp_mode(const MbBase* mb)
{
#if !defined(MB_ENABLE_TCP)
    (void)mb;
    return 0u;
#else
    return (mb && mb->protocol_mode == MB_MODE_TCP) ? 1u : 0u;
#endif
}

uint8_t mbIsValidAddress(uint8_t address)
{
    return (uint8_t)((address >= MB_SLAVE_ADDRESS_MIN &&
                      address <= MB_SLAVE_ADDRESS_MAX) ? 1u : 0u);
}

#if defined(MB_FEATURE_MULTI_ADDRESS)
static uint8_t mb_extra_address_contains(const MbBase* mb, uint8_t address, uint8_t skip_index, uint8_t use_skip)
{
    if (!mb || address == MB_BROADCAST_ADDRESS) {
        return 0u;
    }

    for (uint8_t i = 0u; i < MB_ADDRESS_LIST_SIZE; i++) {
        if (use_skip && i == skip_index) {
            continue;
        }
        if (mb->address_list[i] == address) {
            return 1u;
        }
    }
    return 0u;
}
#endif

uint8_t mb_address_matches(const MbBase* mb, uint8_t address, uint8_t allow_broadcast)
{
    if (!mb) {
        return 0u;
    }
#if !defined(MB_DISABLE_BROADCAST)
    if (allow_broadcast && address == MB_BROADCAST_ADDRESS) {
        return 1u;
    }
#else
    (void)allow_broadcast;
#endif
    if (address == mb->slave_address) {
        return 1u;
    }
#if defined(MB_FEATURE_MULTI_ADDRESS)
    return mb_extra_address_contains(mb, address, 0u, 0u);
#else
    return 0u;
#endif
}

static uint8_t mb_response_slave_address(const MbBase* mb)
{
#if defined(MB_FEATURE_MULTI_ADDRESS)
    if (mb && mb->active_slave_address != 0u) {
        return mb->active_slave_address;
    }
#endif
    return mb ? mb->slave_address : 0u;
}

#if defined(MB_FEATURE_REQUEST_HOOKS)
static uint8_t mb_normalize_hook_exception(uint8_t status)
{
    if (status == MB_STATUS_OK) {
        return MB_STATUS_OK;
    }
    if (status <= MB_STATUS_MEMORY_PARITY_ERROR ||
        status == MB_STATUS_GATEWAY_PATH_UNAVAILABLE ||
        status == MB_STATUS_GATEWAY_TARGET_DEVICE_FAILED) {
        return status;
    }
    return MB_STATUS_SLAVE_DEVICE_FAILURE;
}
#endif


/**
 * @brief Returns pointer to response PDU start and validates output buffer presence.
 * @param mb Pointer to Modbus instance context.
 * @return pointer to response PDU start and validates output buffer presence.
 */
static inline uint8_t* mb_out_ptr(MbBase* mb)
{
    /* Points at the first byte of the response PDU (after addr/MBAP as appropriate). */
    /* CRIT-003 FIX: Add NULL check to prevent dereference of NULL buffer */
    if (!mb || !mb->output_buffer) {
        return NULL;
    }
    return mb->output_buffer + mb->pdu_offset;
}

/**
 * @brief Returns request PDU data length excluding transport overhead bytes.
 *
 * The value is derived only from the bound frame length and protocol offsets;
 * it does not require direct access to the request bytes and therefore works
 * for both contiguous and reader-backed frames.
 *
 * @param mb Pointer to Modbus instance context.
 * @return request PDU data length excluding transport overhead bytes.
 */
static inline uint16_t mb_req_data_len(MbBase* mb)
{
    uint16_t req_len;
    uint16_t pdu_off;

    if (!mb) {
        return 0u;
    }

    req_len = mb->request_buffer_length;
    pdu_off = mb->request_pdu_offset;
    if (pdu_off > req_len) {
        return 0u;
    }

    if (!mb_is_tcp_mode(mb)) {
        /* RTU request buffer includes trailing CRC(2), exclude it from PDU data length. */
        if ((uint16_t)(req_len - pdu_off) < 2u) {
            return 0u;
        }
        return (uint16_t)(req_len - pdu_off - 2u);
    }

    /* TCP request buffer already excludes CRC; PDU data starts at request_pdu_offset. */
    return (uint16_t)(req_len - pdu_off);
}

#if MB_HAVE_READ_CATEGORIES || MB_HAVE_WRITE_CATEGORIES || defined(MB_FEATURE_REQUEST_HOOKS)
/* One parser for command handlers, broadcast gating and pre-request intent.
 * It checks syntax and the numerical address range, never tables or permissions. */
static uint8_t mb_parse_request_access(MbBase* mb, uint8_t fc,
                                       uint16_t offset, uint16_t length,
                                       MbRequestAccess* access)
{
    MbRequestAccess parsed;
    uint16_t limit = 1u;
    uint16_t parameter, end;
    uint8_t multiple = 0u;
    int ok = 0;

    parsed.action = MB_REQUEST_READ;
    switch (fc) {
#if !defined(MB_DISABLE_COILS)
        case MB_FC_READ_COILS:
            parsed.area = MB_REQUEST_AREA_COILS; limit = 2000u; break;
        case MB_FC_WRITE_SINGLE_COIL:
            parsed.area = MB_REQUEST_AREA_COILS; parsed.action = MB_REQUEST_WRITE; break;
        case MB_FC_WRITE_MULTIPLE_COILS:
            parsed.area = MB_REQUEST_AREA_COILS; parsed.action = MB_REQUEST_WRITE;
            limit = 1968u; multiple = 1u; break;
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
        case MB_FC_READ_DISCRETE_INPUTS:
            parsed.area = MB_REQUEST_AREA_DISCRETE_INPUTS; limit = 2000u; break;
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
        case MB_FC_READ_HOLDING_REGISTERS:
            parsed.area = MB_REQUEST_AREA_HOLDING_REGISTERS; limit = MB_MAX_REGS_PER_REQ; break;
        case MB_FC_WRITE_SINGLE_REGISTER:
            parsed.area = MB_REQUEST_AREA_HOLDING_REGISTERS; parsed.action = MB_REQUEST_WRITE; break;
        case MB_FC_WRITE_MULTIPLE_REGISTERS:
            parsed.area = MB_REQUEST_AREA_HOLDING_REGISTERS; parsed.action = MB_REQUEST_WRITE;
            limit = MB_MAX_WRITE_REGS_PER_REQ; multiple = 1u; break;
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
        case MB_FC_READ_INPUT_REGISTERS:
            parsed.area = MB_REQUEST_AREA_INPUT_REGISTERS; limit = MB_MAX_REGS_PER_REQ; break;
#endif
        default: return MB_STATUS_ILLEGAL_FUNCTION;
    }
    if (!mb || !access || offset > mb->request_buffer_length ||
        length > (uint16_t)(mb->request_buffer_length-offset) ||
        (multiple ? length < 5u : length != 4u)) {
        return MB_STATUS_ILLEGAL_DATA_VALUE;
    }
    parsed.first_addr = mb_req_read_u16(mb,offset,&ok);
    if (!ok) return MB_STATUS_ILLEGAL_DATA_VALUE;
    parameter = mb_req_read_u16(mb,(uint16_t)(offset+2u),&ok);
    if (!ok) return MB_STATUS_ILLEGAL_DATA_VALUE;
    if (fc == MB_FC_WRITE_SINGLE_COIL || fc == MB_FC_WRITE_SINGLE_REGISTER) {
        if (fc == MB_FC_WRITE_SINGLE_COIL && parameter != 0u && parameter != 0xFF00u)
            return MB_STATUS_ILLEGAL_DATA_VALUE;
        parsed.count = 1u;
    } else {
        parsed.count = parameter;
        if (parsed.count == 0u || parsed.count > limit) return MB_STATUS_ILLEGAL_DATA_VALUE;
    }
    if (multiple) {
        uint8_t bytes = mb_req_read_u8(mb,(uint16_t)(offset+4u),&ok);
        uint16_t expected = fc == MB_FC_WRITE_MULTIPLE_COILS ?
            (uint16_t)((parsed.count+7u)/8u) : (uint16_t)(parsed.count*2u);
        if (!ok || bytes != expected || length != (uint16_t)(5u+bytes))
            return MB_STATUS_ILLEGAL_DATA_VALUE;
    }
    if (!mb_u16_range_end(parsed.first_addr,parsed.count,&end))
        return MB_STATUS_ILLEGAL_DATA_ADDRESS;
    *access = parsed;
    return MB_STATUS_OK;
}
#endif

#if defined(MB_FEATURE_REQUEST_HOOKS)
MbRequestAccessStatus mbDescribeRequestAccess(MbBase* mb,
    const MbValidationResult* request, MbRequestAccess* access)
{
    uint8_t status;
    if (!mb || !request || !access || request->status != MB_VAL_OK)
        return MB_REQUEST_ACCESS_INVALID;
    status = mb_parse_request_access(mb,request->function_code,
                                     request->data_offset,request->data_length,access);
    return status == MB_STATUS_OK ? MB_REQUEST_ACCESS_OK :
           status == MB_STATUS_ILLEGAL_FUNCTION ? MB_REQUEST_ACCESS_UNAVAILABLE : MB_REQUEST_ACCESS_INVALID;
}
#endif


#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
int8_t mb_find_custom_function(const MbBase* mb,
                               uint8_t fc,
                               MbCustomFunctionItem* item)
{
    uint8_t low;
    uint8_t high;

    if (!mb || !mb->custom_functions || mb->custom_function_count == 0u) {
        return -1;
    }

    low = 0u;
    high = mb->custom_function_count;
    while (low < high) {
        uint8_t middle = (uint8_t)(low + (uint8_t)((high - low) / 2u));
        MbCustomFunctionItem candidate;
        MB_TABLE_READ(candidate, mb->custom_functions, middle);
        if (candidate.function_code < fc) {
            low = (uint8_t)(middle + 1u);
        } else if (candidate.function_code > fc) {
            high = middle;
        } else {
            if (item) {
                *item = candidate;
            }
            return 0;
        }
    }
    return -1;
}

int8_t mbBindCustomFunctions(MbBase* mb,
                             const MbCustomFunctionItem* items,
                             uint16_t count)
{
    uint16_t i;
    uint8_t previous_fc = 0u;

    if (!mb) {
        return -1;
    }
    if (!items && count == 0u) {
        mb->custom_functions = NULL;
        mb->custom_function_count = 0u;
        return 0;
    }
    if (!items || count == 0u || count > (uint16_t)MB_FC_REQUEST_MAX) {
        return -1;
    }

    for (i = 0u; i < count; i++) {
        MbCustomFunctionItem item;
        MB_TABLE_READ(item, items, i);
        if (!MB_FC_IS_REQUEST(item.function_code) ||
            mb_is_builtin_function_code(item.function_code) ||
            !item.handler ||
            item.min_request_length > item.max_request_length ||
            item.max_request_length > MB_CUSTOM_FUNCTION_REQUEST_PAYLOAD_MAX ||
            (item.flags & (MbCustomFunctionFlags)~(MB_CUSTOM_FUNCTION_ALLOW_BROADCAST | MB_CUSTOM_FUNCTION_WRITES_DATA)) != 0u ||
            (i != 0u && item.function_code <= previous_fc)) {
            return -1;
        }
        previous_fc = item.function_code;
    }

    mb->custom_functions = items;
    mb->custom_function_count = (uint8_t)count;
    return 0;
}

uint8_t mbCustomFunctionCode(const MbCustomFunctionContext* request)
{
    return request ? request->function_code : 0u;
}

uint8_t mbCustomIsBroadcast(const MbCustomFunctionContext* request)
{
    return request ? request->is_broadcast : 0u;
}

uint16_t mbCustomRequestLength(const MbCustomFunctionContext* request)
{
    return request ? request->request_length : 0u;
}

int8_t mbCustomRequestReadSpan(MbCustomFunctionContext* request,
                               uint16_t offset,
                               uint8_t* dst,
                               uint16_t length)
{
    uint16_t absolute_offset;

    if (!request || !request->mb || request->response_started ||
        (!dst && length != 0u) || offset > request->request_length ||
        length > (uint16_t)(request->request_length - offset) ||
        !mb_u16_add_with_limit(request->mb->request_pdu_offset,
                               offset,
                               UINT16_MAX,
                               &absolute_offset) ||
        mb_req_read_span(request->mb, absolute_offset, dst, length) != 0) {
        if (request) {
            request->failed = 1u;
        }
        return -1;
    }
    return 0;
}

int8_t mbCustomRequestReadU8(MbCustomFunctionContext* request,
                             uint16_t offset,
                             uint8_t* value)
{
    return mbCustomRequestReadSpan(request, offset, value, 1u);
}

int8_t mbCustomRequestReadU16(MbCustomFunctionContext* request,
                              uint16_t offset,
                              uint16_t* value)
{
    uint8_t bytes[2];
    if (!value || mbCustomRequestReadSpan(request, offset, bytes, 2u) != 0) {
        if (request) {
            request->failed = 1u;
        }
        return -1;
    }
    *value = (uint16_t)(((uint16_t)bytes[0] << 8) | (uint16_t)bytes[1]);
    return 0;
}

int8_t mbCustomResponseBegin(MbCustomFunctionContext* request)
{
    MbBase* mb;
    uint16_t initial_length;
    uint16_t required_capacity;

    if (!request || !request->mb || request->response_started) {
        if (request) {
            request->failed = 1u;
        }
        return -1;
    }
    mb = request->mb;
    initial_length = mb_is_tcp_mode(mb) ? 8u : 2u;
    required_capacity = (uint16_t)(initial_length + (mb_is_tcp_mode(mb) ? 0u : 2u));
    if (!mb->output_buffer || required_capacity > mb->output_buffer_size) {
        request->failed = 1u;
        return -1;
    }

    if (mb_is_tcp_mode(mb)) {
        mb->output_buffer[7] = request->function_code;
    } else {
        mb->output_buffer[0] = mb_response_slave_address(mb);
        mb->output_buffer[1] = request->function_code;
    }
    mb->output_buffer_length = initial_length;
    request->response_started = 1u;
    return 0;
}

int8_t mbCustomResponseWriteSpan(MbCustomFunctionContext* request,
                                 const uint8_t* src,
                                 uint16_t length)
{
    MbBase* mb;
    uint16_t trailer_length;
    uint16_t capacity;
    uint16_t available;

    if (!request || !request->mb || !request->response_started ||
        (!src && length != 0u)) {
        if (request) {
            request->failed = 1u;
        }
        return -1;
    }
    mb = request->mb;
    trailer_length = mb_is_tcp_mode(mb) ? 0u : 2u;
    capacity = mb_is_tcp_mode(mb) ? MB_MAX_TCP_FRAME_SIZE : MB_MAX_RTU_FRAME_SIZE;
    if (capacity > mb->output_buffer_size) {
        capacity = mb->output_buffer_size;
    }
    if (mb->output_buffer_length > capacity ||
        trailer_length > (uint16_t)(capacity - mb->output_buffer_length)) {
        request->failed = 1u;
        return -1;
    }
    available = (uint16_t)(capacity - mb->output_buffer_length - trailer_length);
    if (length > available) {
        request->failed = 1u;
        return -1;
    }
    if (length != 0u) {
        memcpy(&mb->output_buffer[mb->output_buffer_length], src, length);
        mb->output_buffer_length = (uint16_t)(mb->output_buffer_length + length);
    }
    return 0;
}

int8_t mbCustomResponseWriteU8(MbCustomFunctionContext* request, uint8_t value)
{
    return mbCustomResponseWriteSpan(request, &value, 1u);
}

int8_t mbCustomResponseWriteU16(MbCustomFunctionContext* request, uint16_t value)
{
    uint8_t bytes[2];
    bytes[0] = (uint8_t)(value >> 8);
    bytes[1] = (uint8_t)(value & 0xFFu);
    return mbCustomResponseWriteSpan(request, bytes, 2u);
}
#endif

#if defined(MB_FEATURE_BROADCAST_RANGES)
static uint8_t mb_broadcast_reg_range_is_allowed(const MbBroadcastRegTableInfo* table,
                                                 uint16_t first_addr,
                                                 uint16_t count)
{
    uint16_t curr = first_addr;
    uint16_t end;

    if (!table || !table->items || table->count == 0u || count == 0u) {
        return 0u;
    }

    if (!mb_u16_range_end(first_addr, count, &end)) {
        return 0u;
    }

    uint16_t i = mb_find_first_range_rule(table->items,
                                          table->count,
                                          (uint16_t)sizeof(MbBroadcastRegRule),
                                          first_addr);
    for (; i < table->count && curr <= end; i++) {
        MbBroadcastRegRule rule;
        uint16_t rule_first;
        uint16_t rule_end;

        MB_TABLE_READ(rule, table->items, i);
        rule_first = rule.first_addr;
        if (!mb_u16_range_end(rule_first, rule.reg_count, &rule_end)) {
            return 0u;
        }

        if (rule_end < curr) {
            continue;
        }
        if (rule_first > curr) {
            return 0u;
        }
        if (rule_end >= end) {
            return 1u;
        }
        curr = (uint16_t)(rule_end + 1u);
    }

    return 0u;
}

static uint8_t mb_broadcast_bit_range_is_allowed(const MbBroadcastBitTableInfo* table,
                                                 uint16_t first_addr,
                                                 uint16_t count)
{
    uint16_t curr = first_addr;
    uint16_t end;

    if (!table || !table->items || table->count == 0u || count == 0u) {
        return 0u;
    }

    if (!mb_u16_range_end(first_addr, count, &end)) {
        return 0u;
    }

    uint16_t i = mb_find_first_range_rule(table->items,
                                          table->count,
                                          (uint16_t)sizeof(MbBroadcastBitRule),
                                          first_addr);
    for (; i < table->count && curr <= end; i++) {
        MbBroadcastBitRule rule;
        uint16_t rule_first;
        uint16_t rule_end;

        MB_TABLE_READ(rule, table->items, i);
        rule_first = rule.first_addr;
        if (!mb_u16_range_end(rule_first, rule.bit_count, &rule_end)) {
            return 0u;
        }

        if (rule_end < curr) {
            continue;
        }
        if (rule_first > curr) {
            return 0u;
        }
        if (rule_end >= end) {
            return 1u;
        }
        curr = (uint16_t)(rule_end + 1u);
    }

    return 0u;
}

static uint8_t mb_broadcast_write_range_allowed(MbBase* mb, uint8_t fc)
{
    MbRequestAccess request;
    if (!mb || !mb->reg_map ||
        mb_parse_request_access(mb,fc,mb->request_pdu_offset,mb_req_data_len(mb),&request) != MB_STATUS_OK ||
        request.action != MB_REQUEST_WRITE) return 0u;
    switch (request.area) {
#if !defined(MB_DISABLE_COILS)
        case MB_REQUEST_AREA_COILS:
            return mb_broadcast_bit_range_is_allowed(&mb->reg_map->coil_broadcast,
                                                     request.first_addr,request.count);
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
        case MB_REQUEST_AREA_HOLDING_REGISTERS:
            return mb_broadcast_reg_range_is_allowed(&mb->reg_map->holding_reg_broadcast,
                                                     request.first_addr,request.count);
#endif
        default: return 0u;
    }
}
#endif

#if !defined(MB_DISABLE_BROADCAST) && (!defined(MB_DISABLE_COILS) || !defined(MB_DISABLE_HOLDING_REGS))
static uint8_t mb_broadcast_write_allowed(MbBase* mb, uint8_t fc)
{
#if defined(MB_FEATURE_BROADCAST_RANGES)
    return mb_broadcast_write_range_allowed(mb, fc);
#else
    (void)mb;
    (void)fc;
    return 1u;
#endif
}
#endif

/**
 * @brief Checks whether prepared response carries exception function code.
 * @param mb Pointer to Modbus instance context.
 * @return Non-zero if current response is an exception frame; otherwise 0.
 */
static int mb_response_is_exception(MbBase* mb)
{
    /* Exception responses set MSB of function code (fc | 0x80). */
    if (!mb || mb->output_buffer_length == 0) {
        return 0;
    }
    uint16_t fc_index = (uint16_t)(mb->pdu_offset + (mb_is_tcp_mode(mb) ? 0u : 1u));
    if (fc_index >= mb->output_buffer_length) {
        return 0;
    }
    return (mb->output_buffer[fc_index] & 0x80u) != 0u;
}

/**
 * @brief Initializes Modbus instance, buffers, callbacks, and runtime state.
 *
 * mbInit - Initialize a Modbus RTU/TCP slave instance.
 * 
 * Initializes all fields including protocol mode, statistics, and callbacks.
 * Called once per MbBase instance at startup.
 * @param mb Pointer to Modbus instance context.
 * @param slave_address Local slave unit identifier.
 * @param output_buffer Caller-provided response buffer.
 * @param output_size Size of output buffer in bytes.
 * @param send_func Transport callback for completed responses.
 * @param send_ctx Transport-owned callback context.
 * @param user_ctx User-owned opaque callback context.
 * @return 0 on successful initialization, -1 on invalid arguments or configuration.
 */
int8_t mbInit(MbBase* mb,
              uint8_t slave_address,
              uint8_t* output_buffer,
              uint16_t output_size,
              MbSendFn send_func,
              void* send_ctx,
              void* user_ctx)
{
    if (!mb) {
        return -1;
    }

    MB_CheckEndian();
    memset(mb, 0, sizeof(*mb));

    if (!output_buffer || output_size < MB_MIN_OUTPUT_BUFFER_SIZE) {
        return -1;
    }
    if (!mbIsValidAddress(slave_address)) {
        return -1;
    }

    mb->slave_address = slave_address;
#if defined(MB_FEATURE_MULTI_ADDRESS)
    mb->active_slave_address = slave_address;
#endif
    mb->output_buffer = output_buffer;
    mb->output_buffer_size = output_size;
    mb->output_buffer_length = 0;
    mb->send_func = send_func;
    mb->send_ctx = send_ctx;
    mb->user_ctx = user_ctx;
#if defined(MB_FEATURE_REQUEST_HOOKS)
    mb->pre_request_hook = NULL;
    mb->pre_request_hook_ctx = NULL;
    mb->post_request_hook = NULL;
    mb->post_request_hook_ctx = NULL;
#endif
#if defined(MB_FEATURE_SERVICE_STATE)
    mb->service_state = MB_SERVICE_STATE_NORMAL;
#endif
    mb->request_buffer = NULL;
    mb->request_buffer_length = 0;
#if defined(MB_FEATURE_FRAME_READER)
    mb->request_reader = NULL;
    mb->request_reader_ctx = NULL;
    mb->request_reader_failed = 0u;
#endif

    /* Access control defaults */
#if defined(MB_FEATURE_ACCESS_CONTROL)
    mb->read_access_level = 0u;
    mb->write_access_level = 0u;
#endif
    #if defined(MB_FEATURE_ACCESS_TIMEOUT)
    mb->read_access_timeout_remaining = 0u;
    mb->write_access_timeout_remaining = 0u;
    for (uint8_t i = 0u; i < MB_ACCESS_LEVEL_TIMEOUT_COUNTERS; i++) {
        mb->read_access_timeout_by_level[i] = 0u;
        mb->write_access_timeout_by_level[i] = 0u;
    }
    #endif

    /* Register map */
    mb->reg_map = NULL;
    
    /* Protocol mode initialization */
#if defined(MB_ENABLE_TCP)
    mb->protocol_mode = MB_MODE_RTU;
    mb->pending_mode = MB_MODE_RTU;
    mb->tcp_transaction_id = 0;
    mb->tcp_unit_id = 0;
#endif
    
    /* Initialize statistics */
    mbResetStatistics(mb);
    
    /* Initialize PDU offsets */
    mb->request_pdu_offset = 0;
    mb->pdu_offset = 0; /* Default to RTU (no MBAP header) */

    return 0;
}

#if defined(MB_FEATURE_WRITE_GUARD)
int8_t mbSetWriteGuard(MbBase* mb, const MbWriteGuard* guard)
{
    if (!mb || (guard && (!guard->try_enter || !guard->leave))) {
        return -1;
    }
    mb->write_guard = guard;
    return 0;
}
#endif

#if defined(MB_FEATURE_EXTERNAL_BUSY)
static bool mb_read_busy_flag(const void* ctx)
{
    return *(const bool*)ctx;
}

int8_t mbBindBusyReader(MbBase* mb, MbBusyReader reader, const void* ctx, MbBusyScope scope)
{
    if (!mb || (scope != MB_BUSY_WRITES && scope != MB_BUSY_ALL)) {
        return -1;
    }
    mb->busy_reader = reader;
    mb->busy_ctx = reader ? ctx : NULL;
    mb->busy_scope = scope;
    return 0;
}

int8_t mbBindBusyFlag(MbBase* mb, const bool* flag, MbBusyScope scope)
{
    return mbBindBusyReader(mb, flag ? mb_read_busy_flag : NULL, flag, scope);
}
#endif

#if defined(MB_FEATURE_REQUEST_HOOKS)
int8_t mbSetPreRequestHook(MbBase* mb, MbPreRequestHook hook, void* ctx)
{
    if (!mb) {
        return -1;
    }

    mb->pre_request_hook = hook;
    mb->pre_request_hook_ctx = ctx;
    return 0;
}

int8_t mbSetPostRequestHook(MbBase* mb, MbPostRequestHook hook, void* ctx)
{
    if (!mb) {
        return -1;
    }

    mb->post_request_hook = hook;
    mb->post_request_hook_ctx = ctx;
    return 0;
}
#endif


int8_t mbSetAddress(MbBase* mb, uint8_t new_address)
{
    if (!mb || !mbIsValidAddress(new_address)) {
        return -1;
    }
#if defined(MB_FEATURE_MULTI_ADDRESS)
    if (mb_extra_address_contains(mb, new_address, 0u, 0u)) {
        return -1;
    }
#endif
    mb->slave_address = new_address;
#if defined(MB_FEATURE_MULTI_ADDRESS)
    mb->active_slave_address = new_address;
#endif
    return 0;
}

int8_t mbSetProtocolMode(MbBase* mb, uint8_t mode)
{
    if (!mb || (mode != MB_MODE_RTU && mode != MB_MODE_TCP)) {
        return -1;
    }

#if defined(MB_ENABLE_TCP)
    mb->pending_mode = mode;
    return 0;
#else
    return (mode == MB_MODE_RTU) ? 0 : -1;
#endif
}

int8_t mbGetProtocolMode(const MbBase* mb)
{
    if (!mb) {
        return -1;
    }
#if defined(MB_ENABLE_TCP)
    return (int8_t)mb->protocol_mode;
#else
    return (int8_t)MB_MODE_RTU;
#endif
}

#if defined(MB_FEATURE_MULTI_ADDRESS)
int8_t mbSetAddressListItem(MbBase* mb, uint8_t list_index, uint8_t new_address)
{
    if (!mb || list_index >= MB_ADDRESS_LIST_SIZE) {
        return -1;
    }

    if (new_address == MB_BROADCAST_ADDRESS) {
        mb->address_list[list_index] = 0u;
        return 0;
    }

    if (!mbIsValidAddress(new_address) || new_address == mb->slave_address) {
        return -1;
    }
    if (mb_extra_address_contains(mb, new_address, list_index, 1u)) {
        return -1;
    }

    mb->address_list[list_index] = new_address;
    return 0;
}
#endif






#if defined(MB_FEATURE_POST_WRITE_HOOKS)

static void mb_run_post_write_handlers(MbBase* mb)
{
    mb_post_mask_t pending;
    const MbPostWriteHandlerTableInfo* handlers;
    uint16_t i;

    if (!mb || !mb->reg_map) {
        return;
    }

    pending = mb->post_write_pending_mask;
    mb->post_write_pending_mask = (mb_post_mask_t)0u;

    if (pending == (mb_post_mask_t)0u) {
        return;
    }

    handlers = &mb->reg_map->post_write_handlers;
    if (!handlers->items || handlers->count == 0u) {
        return;
    }

    for (i = 0u; i < handlers->count; i++) {
        mb_post_mask_t bit = MB_POST_MASK(i);
        if ((pending & bit) != (mb_post_mask_t)0u) {
            MbPostWriteHandlerItem item;
            MB_TABLE_READ(item, handlers->items, i);
            if (item.handler) {
                item.handler(mb->post_write_success, item.ctx);
            }
        }
    }
}
#else
#define mb_run_post_write_handlers(...) MB_LOG_NOOP(__VA_ARGS__)
#endif





/*
 * ============================================================================
 * STATISTICS
 * ============================================================================
 */

/**
 * @brief Clears runtime statistics counters.
 *
 * mbResetStatistics - Reset all statistics counters to zero.
 * 
 * Called at initialization and when user wants to clear counters.
 * @param mb Pointer to Modbus instance context.
 */
void mbResetStatistics(MbBase* mb)
{
    if (!mb) {
        return;
    }
#if defined(MB_FEATURE_STATS)
    /* Full reset of runtime counters. */
    mb->stats.frames_received = 0;
    mb->stats.frames_sent = 0;
    mb->stats.crc_errors = 0;
    mb->stats.length_errors = 0;
    mb->stats.address_errors = 0;
    mb->stats.unsupported_fc_errors = 0;
    mb->stats.broadcast_frames = 0;
    mb->stats.exception_responses_sent = 0;
    mb->stats.callback_errors = 0;
#if defined(MB_FEATURE_STATS_PER_FC)
    mb->stats.fc1_requests = 0;
    mb->stats.fc2_requests = 0;
    mb->stats.fc3_requests = 0;
    mb->stats.fc4_requests = 0;
    mb->stats.fc5_requests = 0;
    mb->stats.fc6_requests = 0;
    mb->stats.fc15_requests = 0;
    mb->stats.fc16_requests = 0;
#endif
#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
    mb->stats.custom_function_requests = 0;
#endif
#endif
}

/**
 * @brief Copies runtime statistics snapshot from instance.
 *
 * mbGetStatistics - Get a snapshot of current statistics.
 * 
 * Copies all statistics counters to provided buffer.
 * Useful for reading statistics from different context than the one
 * that modifies them (e.g., monitoring task vs. Modbus task).
 * @param mb Pointer to Modbus instance context.
 * @param stats Input parameter.
 */
void mbGetStatistics(MbBase* mb, MbStats* stats)
{
    if (!mb || !stats) {
        return;
    }
#if defined(MB_FEATURE_STATS)
    /* Snapshot for external readers (single-writer model). */
    /* Not atomic across fields; external sync required for multithreaded reads. */
    stats->frames_received = mb->stats.frames_received;
    stats->frames_sent = mb->stats.frames_sent;
    stats->crc_errors = mb->stats.crc_errors;
    stats->length_errors = mb->stats.length_errors;
    stats->address_errors = mb->stats.address_errors;
    stats->unsupported_fc_errors = mb->stats.unsupported_fc_errors;
    stats->broadcast_frames = mb->stats.broadcast_frames;
    stats->exception_responses_sent = mb->stats.exception_responses_sent;
    stats->callback_errors = mb->stats.callback_errors;
#if defined(MB_FEATURE_STATS_PER_FC)
    stats->fc1_requests = mb->stats.fc1_requests;
    stats->fc2_requests = mb->stats.fc2_requests;
    stats->fc3_requests = mb->stats.fc3_requests;
    stats->fc4_requests = mb->stats.fc4_requests;
    stats->fc5_requests = mb->stats.fc5_requests;
    stats->fc6_requests = mb->stats.fc6_requests;
    stats->fc15_requests = mb->stats.fc15_requests;
    stats->fc16_requests = mb->stats.fc16_requests;
#endif
#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
    stats->custom_function_requests = mb->stats.custom_function_requests;
#endif
#else
    memset(stats, 0, sizeof(*stats));
#endif
}


/*
 * ============================================================================
 * FRAME VALIDATION
 * ============================================================================
 */

/**
 * @brief Validates incoming request according to current protocol mode.
 *
 * mbValidateRequest - Centralized frame validation (protocol-agnostic).
 * 
 * Entry point for frame validation. Increments frame counter, then dispatches
 * to protocol-specific validator (RTU or TCP).
 *
 * VALIDATION ORDER (by precedence):
 * 1. Frame length check
 * 2. RTU slave address relevance before CRC; TCP MBAP validation
 * 3. RTU CRC validation
 * 4. Function code support
 * 
 * NOTE: Validation is pure -- no response is generated here. The main entry point
 * (mbProcessFrame) decides whether to send exception based on
 * broadcast status.
 * @param mb Pointer to Modbus instance context.
 * @return Validation result structure with status and parsed metadata.
 */
MbValidationResult mbValidateRequest(MbBase* mb)
{
    /* Count every frame before protocol-specific validation. */
    /* Increment frame counter */
    MB_STATS_INC(mb, frames_received);
    
    /* Dispatch to protocol-specific validator */
    if (mb_is_tcp_mode(mb)) {
#if defined(MB_ENABLE_TCP)
        return mbValidateTcpFrame(mb);
#else
        return mbValidateRtuFrame(mb);
#endif
    } else {
        return mbValidateRtuFrame(mb);
    }
}


/*
 * ============================================================================
 * RESPONSE BUFFER ACCESS (FOR CALLBACKS)
 * ============================================================================
 */



/*
 * ============================================================================
 * REQUEST BUFFER ACCESS (FOR CALLBACKS)
 * ============================================================================
 */




/*
 * ============================================================================
 * INTERNAL HELPER: BUILD EXCEPTION RESPONSE
 * ============================================================================
 */

/**
 * @brief Builds an exception response PDU for the given function and exception code.
 *
 * build_exception_response - Populate buffer with Modbus exception response.
 * 
 * Called by handlers when an error condition is detected. Populates the
 * output buffer with an exception frame that will be finalized by
 * mb_build_rtu_response() or mb_build_tcp_response().
 * 
 * Exception frame format:
 * [address][function_code + 0x80][exception_code]
 * 
 * After this function returns, the main loop will:
 * 1. Call mb_build_rtu_response() or mb_build_tcp_response() to finalize
 * 2. Call send_func() to transmit (unless broadcast)
 * 
 * NOTE: This function only populates the buffer. It does NOT send.
 * For broadcast frames, the main loop skips the send entirely.
 * @param mb Pointer to Modbus instance context.
 * @param fc Modbus function code.
 * @param exception_code Modbus exception status code.
 */
static void build_exception_response(MbBase* mb, uint8_t fc, uint8_t exception_code)
{
    uint16_t required_len;
    /* Build exception response payload at PDU offset
     * RTU: [address][function|0x80][exception]
     * TCP: [function|0x80][exception]  (address/unit_id already in MBAP header)
     */
    uint8_t* out = mb_out_ptr(mb);
    if (!out) {
        return; /* Output buffer pointer is NULL */
    }
    
    required_len = mb_is_tcp_mode(mb) ? 2u : 3u;
    if (mb->pdu_offset > mb->output_buffer_size ||
        required_len > (uint16_t)(mb->output_buffer_size - mb->pdu_offset)) {
        mb->output_buffer_length = 0u;
        return;
    }

    if (!mb_is_tcp_mode(mb)) {
        /* RTU: Write address (slave_address) first */
        out[0] = mb_response_slave_address(mb);
        out[1] = fc + 0x80;
        out[2] = exception_code;
        mb->output_buffer_length = (uint16_t)(mb->pdu_offset + 3);
    } else {
        /* TCP: Skip address/unit_id (already in MBAP), write function|0x80 and exception directly */
        out[0] = fc + 0x80;
        out[1] = exception_code;
        mb->output_buffer_length = (uint16_t)(mb->pdu_offset + 2);
    }
    MB_STATS_INC(mb, exception_responses_sent);
}

#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
static uint8_t mb_custom_exception_is_valid(uint8_t status)
{
    return (uint8_t)(((status >= MB_STATUS_ILLEGAL_FUNCTION &&
                       status <= MB_STATUS_MEMORY_PARITY_ERROR) ||
                      status == MB_STATUS_GATEWAY_PATH_UNAVAILABLE ||
                      status == MB_STATUS_GATEWAY_TARGET_DEVICE_FAILED) ? 1u : 0u);
}

static uint8_t mb_dispatch_custom_function(MbBase* mb,
                                           const MbCustomFunctionItem* item,
                                           uint8_t is_broadcast)
{
    MbCustomFunctionContext request;
    uint16_t request_length;
    uint8_t status;

    if (!mb || !item || !item->handler) {
        if (mb && !is_broadcast) {
            build_exception_response(mb, item ? item->function_code : 0u,
                                     MB_STATUS_SLAVE_DEVICE_FAILURE);
        }
        return 0u;
    }
    if (is_broadcast &&
        (item->flags & MB_CUSTOM_FUNCTION_ALLOW_BROADCAST) == 0u) {
        return 0u;
    }

    request_length = mb_req_data_len(mb);
    if (request_length < item->min_request_length ||
        request_length > item->max_request_length) {
        if (!is_broadcast) {
            build_exception_response(mb, item->function_code,
                                     MB_STATUS_ILLEGAL_DATA_VALUE);
        }
        return 0u;
    }

    request.mb = mb;
    request.request_length = request_length;
    request.function_code = item->function_code;
    request.is_broadcast = is_broadcast;
    request.response_started = 0u;
    request.failed = 0u;

    status = item->handler(&request, item->ctx);
    if (request.failed ||
        (status != MB_STATUS_OK && !mb_custom_exception_is_valid(status))) {
        status = MB_STATUS_SLAVE_DEVICE_FAILURE;
        MB_STATS_INC(mb, callback_errors);
    }

    if (status != MB_STATUS_OK) {
        if (!is_broadcast) {
            build_exception_response(mb, item->function_code, status);
        }
        return 0u;
    }

    if (!request.response_started && mbCustomResponseBegin(&request) != 0) {
        if (!is_broadcast) {
            build_exception_response(mb, item->function_code,
                                     MB_STATUS_SLAVE_DEVICE_FAILURE);
        }
        MB_STATS_INC(mb, callback_errors);
        return 0u;
    }
    return 1u;
}
#endif

#if MB_HAVE_WRITE_CATEGORIES
/**
 * @brief Builds echo-style success response for write function codes.
 *
 * write_echo_response - Echo request data in response (for write single operations).
 * 
 * Used by FC 5 (write single coil) and FC 6 (write single register) to
 * echo the address and value from the request.
 * 
 * PARAMETERS:
 * mb     - Modbus instance
 * fc     - Function code
 * size   - Total response size including FC (6 for RTU, 5 for TCP)
 * @param mb Pointer to Modbus instance context.
 * @param fc Modbus function code.
 * @param size Input parameter.
 * @return 0 on success, -1 if response cannot be built.
 */
static int8_t write_echo_response(MbBase* mb, uint8_t fc, uint16_t size)
{
    uint8_t* out = mb_out_ptr(mb);
    uint8_t echo[4];

    if (!out) {
        return -1; /* Output buffer pointer is NULL */
    }
    if (mb_req_read_span(mb, mb->request_pdu_offset, echo, (uint16_t)sizeof(echo)) != 0) {
        return -1;
    }
    
    /* Pre-allocate exact response size (6 bytes for RTU, 5 for TCP) */
    if (mb->pdu_offset > mb->output_buffer_size ||
        size > (uint16_t)(mb->output_buffer_size - mb->pdu_offset)) {
        return -1;
    }

    if (!mb_is_tcp_mode(mb)) {
        out[0] = mb_response_slave_address(mb);
        out[1] = fc;
        memcpy(&out[2], echo, sizeof(echo));  /* Echo addr_hi, addr_lo, value_hi, value_lo */
        mb->output_buffer_length = (uint16_t)(mb->pdu_offset + 6);
    } else {
        out[0] = fc;
        memcpy(&out[1], echo, sizeof(echo));  /* Echo addr_hi, addr_lo, value_hi, value_lo */
        mb->output_buffer_length = (uint16_t)(mb->pdu_offset + 5);
    }
    return 0;
}
#endif

/* ========================================================================
 * TABLE-DRIVEN ACCESS HELPERS
 * ======================================================================== */



/**
 * @brief Reads one requested coil bit from FC5/FC15 payload.
 * @param mb Pointer to Modbus instance context.
 * @param fc Modbus function code.
 * @param index Zero-based element index.
 * @param ok Input parameter.
 * @return Requested coil bit value (0/1); sets ok flag on success.
 */
#if MB_HAVE_BIT_WRITE_CATEGORIES
uint8_t mb_get_req_coil_bit(MbBase* mb, uint8_t fc, uint16_t index, int* ok)
{
    /* Extract a coil bit from request payload with bounds validation. */
    if (ok) {
        *ok = 0;
    }
    if (!mb) {
        return 0;
    }
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    if (mb->write_transaction_phase != 0u) {
        uint16_t byte_index = (uint16_t)(index / 8u);
        uint8_t bit_index = (uint8_t)(index % 8u);
        if (byte_index >= mb->write_transaction_window_length) {
            return 0u;
        }
        if (ok) {
            *ok = 1;
        }
        return (uint8_t)((mb->write_transaction_window[byte_index] >> bit_index) & 0x01u);
    }
#endif
    if (fc == MB_FC_WRITE_SINGLE_COIL) {
        if (index != 0) {
            return 0;
        }
        uint16_t value_abs = (uint16_t)(mb->request_pdu_offset + 2);
        uint16_t value = mb_req_read_u16(mb, value_abs, ok);
        if (ok && !*ok) {
            return 0;
        }
        if (ok) {
            *ok = 1;
        }
        return (value == 0xFF00u) ? 1u : 0u;
    } else {
        uint16_t byte_index = index / 8u;
        uint16_t bit_index = index % 8u;
        uint16_t data_byte_abs = (uint16_t)(mb->request_pdu_offset + 5 + byte_index);
        uint8_t packed = mb_req_read_u8(mb, data_byte_abs, ok);
        if (ok && !*ok) {
            return 0;
        }
        if (ok) {
            *ok = 1;
        }
        return (uint8_t)((packed >> bit_index) & 0x01u);
    }
}
#endif

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED) && MB_HAVE_WRITE_CATEGORIES
static int mb_buffered_write_begin(MbBase* mb, uint8_t fc, uint16_t count)
{
    uint16_t byte_count;
    uint16_t payload_offset;

    if (!mb || mb->write_transaction_phase != 0u || count == 0u) {
        return -1;
    }
    byte_count = (fc == MB_FC_WRITE_SINGLE_REGISTER ||
                  fc == MB_FC_WRITE_MULTIPLE_REGISTERS)
        ? (uint16_t)(count * 2u)
        : (uint16_t)((count + 7u) / 8u);
    if (byte_count == 0u || byte_count > (uint16_t)sizeof(mb->write_transaction_window)) {
        return -1;
    }

    if (fc == MB_FC_WRITE_SINGLE_REGISTER || fc == MB_FC_WRITE_MULTIPLE_REGISTERS) {
#if MB_HAVE_REG_WRITE_CATEGORIES
        payload_offset = (uint16_t)(mb->request_pdu_offset +
                                    (fc == MB_FC_WRITE_SINGLE_REGISTER ? 2u : 5u));
        if (mb_req_read_span(mb,
                             payload_offset,
                             &mb->write_transaction_window[MB_WRITE_TRANSACTION_REGISTER_PAYLOAD_OFFSET],
                             byte_count) != 0) {
            return -1;
        }
#else
        return -1;
#endif
    } else {
#if MB_HAVE_BIT_WRITE_CATEGORIES
        if (fc == MB_FC_WRITE_MULTIPLE_COILS) {
            payload_offset = (uint16_t)(mb->request_pdu_offset + 5u);
            if (mb_req_read_span(mb,
                                 payload_offset,
                                 mb->write_transaction_window,
                                 byte_count) != 0) {
                return -1;
            }
        } else {
            int ok = 0;
            uint8_t bit = mb_get_req_coil_bit(mb, fc, 0u, &ok);
            if (!ok) {
                return -1;
            }
            mb->write_transaction_window[0] = bit;
        }
#else
        return -1;
#endif
    }
    mb->write_transaction_window_length = byte_count;
    mb->write_transaction_phase = 1u;
    return 0;
}

static void mb_buffered_write_end(MbBase* mb)
{
    if (!mb) {
        return;
    }
    mb->write_transaction_phase = 0u;
    mb->write_transaction_window_length = 0u;
}
#endif

#if MB_HAVE_READ_CATEGORIES || MB_HAVE_WRITE_CATEGORIES
#endif



/*
 * ============================================================================
 * FUNCTION CODE HANDLERS (FC 1-6, 15-16)
 * ============================================================================
 * 
 * HANDLER ARCHITECTURE:
 * 
 * Each handler is responsible for:
 *   1. Extract request parameters (address, count, etc.)
 *   2. Validate parameters (e.g., count > 0, within limits)
 *   3. Call the appropriate callback to read/write data
 *   4. On callback error: call build_exception_response() and return
 *   5. On success: populate output_buffer with response frame (NO CRC/MBAP)
 *   6. Set output_buffer_length to response length (excluding CRC/MBAP)
 *   7. Return to main loop
 * 
 * The main loop (mbProcessFrame) then:
 *   1. Calls mb_build_rtu_response() or mb_build_tcp_response() to finalize
 *   2. Calls send_func() once (unless broadcast)
 * 
 * Handler boundary:
 *   - Handlers use build_exception_response() for Modbus exceptions
 *   - Handlers do not append CRC themselves
 *   - Handlers do not call send_func() themselves
 *   - Handlers increment stats.callback_errors when callback fails
 *   - Handlers populate output_buffer only; main loop handles send
 */

#if MB_HAVE_BIT_READ_CATEGORIES
/**
 * @brief Shared FC1/FC2 read path: validates request, reads bits, and builds response payload.
 *
 * FC 1: Read Coils
 * 
 * Request:  [addr][fc=1][start_addr_hi][start_addr_lo][count_hi][count_lo][crc_lo][crc_hi]
 * Response: [addr][fc=1][byte_count][coil_data_bytes...][crc_lo][crc_hi]
 * 
 * The callback is responsible for populating coil data via mbWriteCoilToResponse().
 * @param mb Pointer to Modbus instance context.
 * @param tbl Pointer to table metadata/descriptor.
 * @param fc Modbus function code.
 */
static void handle_read_bits_common(MbBase* mb,
                                    const MbTableInfo* tbl,
                                    const MbBitAccessTableInfo* access,
                                    uint8_t is_discrete_input_table,
                                    uint8_t fc)
{
    MbRequestAccess request;
    uint16_t start_addr, count;
    uint16_t byte_count, total_response_size;
    uint8_t* out;
    uint8_t parse_status = mb_parse_request_access(mb,fc,mb->request_pdu_offset,
                                                  mb_req_data_len(mb),&request);
    if (parse_status != MB_STATUS_OK) {
        build_exception_response(mb,fc,parse_status);
        return;
    }
    start_addr = request.first_addr;
    count = request.count;

    mb_log_request_event(mb, fc, start_addr, count);

    if (!tbl || tbl->count == 0u) {
        build_exception_response(mb, fc, MB_STATUS_ILLEGAL_DATA_ADDRESS);
        return;
    }

    byte_count = (uint16_t)((count + 7u) / 8u);
    total_response_size = mb_is_tcp_mode(mb) ? (uint16_t)(2u + byte_count) : (uint16_t)(3u + byte_count);

    if ((uint32_t)mb->pdu_offset + total_response_size +
        (mb_is_tcp_mode(mb) ? 0u : 2u) > mb->output_buffer_size) {
        build_exception_response(mb, fc, MB_STATUS_SLAVE_DEVICE_FAILURE);
        return;
    }

    out = mb_out_ptr(mb);
    if (!out) {
        build_exception_response(mb, fc, MB_STATUS_SLAVE_DEVICE_FAILURE);
        return;
    }
    if (!mb_is_tcp_mode(mb)) {
        out[0] = mb_response_slave_address(mb);
        out[1] = fc;
        out[2] = (uint8_t)byte_count;
    } else {
        out[0] = fc;
        out[1] = (uint8_t)byte_count;
    }
    mb->output_buffer_length = (uint16_t)(mb->pdu_offset + total_response_size);

    {
        uint8_t status = mb_table_read_bits(mb,
                                            tbl,
                                            access,
                                            fc,
                                            start_addr,
                                            count,
                                            is_discrete_input_table);
        if (status != MB_STATUS_OK) {
            build_exception_response(mb, fc, status);
            return;
        }
    }
}
#endif

#if !defined(MB_DISABLE_COILS)
/**
 * @brief Handles FC1 (Read Coils) using configured coil table.
 * @param mb Pointer to Modbus instance context.
 */
static void handle_fc1_read_coils(MbBase* mb)
{
    if (!mb) {
        return;
    }
    if (!mb->reg_map) {
        build_exception_response(mb, MB_FC_READ_COILS, MB_STATUS_SLAVE_DEVICE_FAILURE);
        return;
    }
    handle_read_bits_common(mb,
                            &mb->reg_map->coils,
                            MB_MAP_COIL_ACCESS_PTR(mb->reg_map),
                            0u,
                            MB_FC_READ_COILS);
}
#endif

#if !defined(MB_DISABLE_DISCRETE_INPUTS)
/**
 * @brief Handles FC2 (Read Discrete Inputs) using configured discrete-input table.
 * @param mb Pointer to Modbus instance context.
 */
static void handle_fc2_read_discrete_inputs(MbBase* mb)
{
    if (!mb) {
        return;
    }
    if (!mb->reg_map) {
        build_exception_response(mb, MB_FC_READ_DISCRETE_INPUTS, MB_STATUS_SLAVE_DEVICE_FAILURE);
        return;
    }
    handle_read_bits_common(mb,
                            &mb->reg_map->discrete_inputs,
                            MB_MAP_DISCRETE_INPUT_ACCESS_PTR(mb->reg_map),
                            1u,
                            MB_FC_READ_DISCRETE_INPUTS);
}
#endif

#if MB_HAVE_REG_READ_CATEGORIES
/**
 * @brief Shared FC3/FC4 read path: validates request, reads registers, and builds response payload.
 * @param mb Pointer to Modbus instance context.
 * @param tbl Pointer to table metadata/descriptor.
 * @param fc Modbus function code.
 */
static void handle_read_regs_common(MbBase* mb,
                                    const MbTableInfo* tbl,
                                    const MbRegAccessTableInfo* access,
                                    uint8_t fc,
                                    uint8_t is_input_table)
{
    MbRequestAccess request;
    uint16_t start_addr, count;
    uint16_t byte_count, total_response_size;
    uint8_t* out;
    uint8_t parse_status = mb_parse_request_access(mb,fc,mb->request_pdu_offset,
                                                  mb_req_data_len(mb),&request);
    if (parse_status != MB_STATUS_OK) {
        build_exception_response(mb,fc,parse_status);
        return;
    }
    start_addr = request.first_addr;
    count = request.count;

    mb_log_request_event(mb, fc, start_addr, count);

    if (!tbl || tbl->count == 0u) {
        build_exception_response(mb, fc, MB_STATUS_ILLEGAL_DATA_ADDRESS);
        return;
    }

    byte_count = (uint16_t)(count * 2u);
    total_response_size = mb_is_tcp_mode(mb) ? (uint16_t)(2u + byte_count) : (uint16_t)(3u + byte_count);

    if ((uint32_t)mb->pdu_offset + total_response_size +
        (mb_is_tcp_mode(mb) ? 0u : 2u) > mb->output_buffer_size) {
        build_exception_response(mb, fc, MB_STATUS_SLAVE_DEVICE_FAILURE);
        return;
    }

    out = mb_out_ptr(mb);
    if (!out) {
        build_exception_response(mb, fc, MB_STATUS_SLAVE_DEVICE_FAILURE);
        return;
    }
    if (!mb_is_tcp_mode(mb)) {
        out[0] = mb_response_slave_address(mb);
        out[1] = fc;
        out[2] = (uint8_t)byte_count;
    } else {
        out[0] = fc;
        out[1] = (uint8_t)byte_count;
    }
    mb->output_buffer_length = (uint16_t)(mb->pdu_offset + total_response_size);

    {
        uint8_t status = mb_table_read_regs(mb,
                                            tbl,
                                            access,
                                            fc,
                                            start_addr,
                                            count,
                                            is_input_table);
        if (status != MB_STATUS_OK) {
            build_exception_response(mb, fc, status);
            return;
        }
    }
}
#endif

#if !defined(MB_DISABLE_HOLDING_REGS)
/**
 * @brief Handles FC3 (Read Holding Registers) using configured holding-register table.
 * @param mb Pointer to Modbus instance context.
 */
static void handle_fc3_read_holding_registers(MbBase* mb)
{
    if (!mb) {
        return;
    }
    if (!mb->reg_map) {
        build_exception_response(mb, MB_FC_READ_HOLDING_REGISTERS, MB_STATUS_SLAVE_DEVICE_FAILURE);
        return;
    }
    handle_read_regs_common(mb,
                            &mb->reg_map->holding_regs,
                            MB_MAP_HOLDING_ACCESS_PTR(mb->reg_map),
                            MB_FC_READ_HOLDING_REGISTERS,
                            0u);
}
#endif

#if !defined(MB_DISABLE_INPUT_REGS)
/**
 * @brief Handles FC4 (Read Input Registers) using configured input-register table.
 * @param mb Pointer to Modbus instance context.
 */
static void handle_fc4_read_input_registers(MbBase* mb)
{
    if (!mb) {
        return;
    }
    if (!mb->reg_map) {
        build_exception_response(mb, MB_FC_READ_INPUT_REGISTERS, MB_STATUS_SLAVE_DEVICE_FAILURE);
        return;
    }
    handle_read_regs_common(mb,
                            &mb->reg_map->input_regs,
                            MB_MAP_INPUT_ACCESS_PTR(mb->reg_map),
                            MB_FC_READ_INPUT_REGISTERS,
                            1u);
}
#endif

#if !defined(MB_DISABLE_COILS)
/**
 * @brief Handles FC5/FC15 write-coils requests and generates echo response.
 * @param mb Pointer to Modbus instance context.
 * @param fc Modbus function code.
 */
static void handle_write_coils(MbBase* mb, uint8_t fc)
{
    MbRequestAccess request;
    uint16_t addr, count;
    uint8_t parse_status = mb_parse_request_access(mb,fc,mb->request_pdu_offset,
                                                  mb_req_data_len(mb),&request);
    if (parse_status != MB_STATUS_OK) {
        build_exception_response(mb,fc,parse_status);
        return;
    }
    addr = request.first_addr;
    count = request.count;

    mb_log_request_event(mb, fc, addr, count);

    if (!mb->reg_map || mb->reg_map->coils.count == 0u) {
        build_exception_response(mb, fc, MB_STATUS_ILLEGAL_DATA_ADDRESS);
        return;
    }

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    if (mb_buffered_write_begin(mb, fc, count) != 0) {
        build_exception_response(mb, fc, MB_STATUS_SLAVE_DEVICE_FAILURE);
        return;
    }
#endif
    uint8_t status = mb_table_write_bits(mb,
                                         &mb->reg_map->coils,
                                         MB_MAP_COIL_ACCESS_PTR(mb->reg_map),
                                         MB_MAP_COIL_VALIDATIONS_PTR(mb->reg_map),
                                         fc,
                                         addr,
                                         count);
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    mb_buffered_write_end(mb);
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    mb->post_write_success = (status == MB_STATUS_OK);
#endif
    if (status != MB_STATUS_OK) {
        build_exception_response(mb, fc, status);
        return;
    }

    uint16_t resp_size = mb_is_tcp_mode(mb) ? 5u : 6u;
    if (write_echo_response(mb, fc, resp_size) != 0) {
        build_exception_response(mb, fc, MB_STATUS_SLAVE_DEVICE_FAILURE);
    }
}
#endif

#if !defined(MB_DISABLE_HOLDING_REGS)
/**
 * @brief Handles FC6/FC16 write-register requests and generates echo response.
 * @param mb Pointer to Modbus instance context.
 * @param fc Modbus function code.
 */
static void handle_write_registers(MbBase* mb, uint8_t fc)
{
    MbRequestAccess request;
    uint16_t addr, count;
    uint8_t parse_status = mb_parse_request_access(mb,fc,mb->request_pdu_offset,
                                                  mb_req_data_len(mb),&request);
    if (parse_status != MB_STATUS_OK) {
        build_exception_response(mb,fc,parse_status);
        return;
    }
    addr = request.first_addr;
    count = request.count;

    mb_log_request_event(mb, fc, addr, count);

    if (!mb->reg_map || mb->reg_map->holding_regs.count == 0u) {
        build_exception_response(mb, fc, MB_STATUS_ILLEGAL_DATA_ADDRESS);
        return;
    }

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    if (mb_buffered_write_begin(mb, fc, count) != 0) {
        build_exception_response(mb, fc, MB_STATUS_SLAVE_DEVICE_FAILURE);
        return;
    }
#endif
    uint8_t status = mb_table_write_regs(mb,
                                         &mb->reg_map->holding_regs,
                                         MB_MAP_HOLDING_VALIDATIONS_PTR(mb->reg_map),
                                         MB_MAP_HOLDING_ACCESS_PTR(mb->reg_map),
                                         fc,
                                         addr,
                                         count);
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    mb_buffered_write_end(mb);
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    mb->post_write_success = (status == MB_STATUS_OK);
#endif
    if (status != MB_STATUS_OK) {
        build_exception_response(mb, fc, status);
        return;
    }

    uint16_t resp_size = mb_is_tcp_mode(mb) ? 5u : 6u;
    if (write_echo_response(mb, fc, resp_size) != 0) {
        build_exception_response(mb, fc, MB_STATUS_SLAVE_DEVICE_FAILURE);
    }
}
#endif

/**
 * @brief Main request-processing pipeline: validate, dispatch handler, build, and send response.
 *
 * MAIN FRAME PROCESSING ENTRY POINT
 * 
 * CONTROL FLOW:
 * 1. Apply pending_mode (protocol switching at frame boundary)
 * 2. Validate frame (mbValidateRequest)
 * 3. Check broadcast flag
 * 4. If validation fails:
 * - If NOT broadcast: call build_exception_response, populate buffer
 * - If broadcast: skip send entirely
 * 5. If validation succeeds:
 * - Dispatch to handler (handler only populates buffer)
 * 6. Call response finalizer (mb_build_rtu_response or mb_build_tcp_response)
 * 7. If NOT broadcast AND output_buffer_length > 0:
 * - Call send_func() once with populated buffer
 * 8. If broadcast:
 * - Skip send entirely (even exception responses suppressed)
 * 9. Optionally clear buffers if #define flags enabled
 * 
 * BROADCAST HANDLING:
 * - RTU broadcast frames (address 0) never receive responses
 * - This includes exception responses for unsupported FC or invalid data
 * - Broadcast frames are still processed (to update state), just not responded to
 * 
 * PROTOCOL MODE SWITCHING:
 * - At frame boundary, check pending_mode and apply if different
 * - Allows dynamic switching (RTU <-> TCP) with frame-boundary semantics
 * - Switching within a frame is not supported (would break frame parsing)
 * @param mb Pointer to Modbus instance context.
 * @param ucInData Pointer to received Modbus frame bytes.
 * @param usLength Received frame length in bytes.
 */
static MbProcessResult mb_process_bound_frame(MbBase* mb)
{
    MbProcessResult result = {
        MB_PROCESS_INTERNAL_ERROR,
        MB_VAL_NOT_RUN,
        MB_STATUS_OK,
        MB_SEND_NOT_ATTEMPTED,
        0u,
        0u,
        0u
    };
    /* High-level flow:
     * 1) Bind request buffer, clear output
     * 2) Apply pending protocol mode
     * 3) Validate frame (length/CRC/MBAP/address/FC)
     * 4) Handle broadcast rules
     * 5) Dispatch handler (builds response PDU only)
     * 6) Finalize response (CRC or MBAP) and send once
     */
    /* Validate input (Issue 2.6: NULL buffer check) */
    if (!mb) {
        result.outcome = MB_PROCESS_INVALID_ARGUMENT;
        return result;
    }
    
    /* Check output buffer is valid before any handler execution */
    if (!mb->output_buffer || mb->output_buffer_size == 0) {
        /* Can't build response without output buffer */
        return result;
    }
    
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    mb->post_write_pending_mask = (mb_post_mask_t)0u;
    mb->post_write_success = true;
#endif
    /* ========================================================================
     * OUTPUT BUFFER CLEANUP (before any processing)
     * ======================================================================== */
#if defined(MB_CLEAR_OUTPUT_AFTER_SEND)
    /* Clear output buffer before building new response */
    if (mb->output_buffer && mb->output_buffer_size > 0) {
        memset(mb->output_buffer, 0, mb->output_buffer_size);
    }
#endif
    mb->output_buffer_length = 0;  /* Clear output buffer for new response */
    
    /* Control flag: set to 0 to skip response building/sending */
    int should_respond = 1;
    int request_success = 0;
#if defined(MB_FEATURE_WRITE_GUARD)
    const MbWriteGuard* acquired_guard = NULL;
#endif
#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
    uint8_t is_custom_function = 0u;
    MbCustomFunctionItem custom_function;
#endif
#if defined(MB_FEATURE_REQUEST_HOOKS)
    uint8_t post_request_pending = 0u;
#endif
    
    /* ========================================================================
     * PROTOCOL MODE SWITCHING (at frame boundary)
     * ======================================================================== */
#if defined(MB_ENABLE_TCP)
    if (mb->pending_mode != mb->protocol_mode) {
        uint8_t old_mode = mb->protocol_mode;
        mb->protocol_mode = mb->pending_mode;
        mb_log_protocol_mode_change(mb, old_mode, mb->protocol_mode);
        (void)old_mode;
    }
#endif

    if (mb->request_buffer) {
        mb_log_bus_frame_event(mb, MB_LOG_DIR_RX, mb->request_buffer, mb->request_buffer_length);
    }
    
    /* ========================================================================
     * FRAME VALIDATION (centralized, protocol-aware)
     * ======================================================================== */
    MbValidationResult validation = mbValidateRequest(mb);
    result.validation_status = validation.status;
    
    /* Set PDU offsets for this frame (make handlers work protocol-agnostic) */
    mb->request_pdu_offset = validation.data_offset;
    mb->pdu_offset = mb_is_tcp_mode(mb) ? 7u : 0u;

    /* ========================================================================
     * BROADCAST HANDLING
     * ======================================================================== */
#if defined(MB_DISABLE_BROADCAST)
    const uint8_t is_broadcast = 0u;
#else
    uint8_t is_broadcast = validation.is_broadcast;
#endif

    if (mb->request_buffer &&
        validation.status != MB_VAL_INVALID_LENGTH &&
        validation.status != MB_VAL_WRONG_ADDRESS) {
        mb_log_frame_event(mb, MB_EVT_REQ_RX, MB_LOG_DIR_RX, mb->request_buffer, mb->request_buffer_length);
    }
    
    if (validation.status != MB_VAL_OK) {
        /* Validation failed */
        if (!is_broadcast) {
            /* Send exception response for unicast frames only */
            
            /* Map validation status to exception code */
            uint8_t exception_code;
            int send_exception = 1;
            switch (validation.status) {
                case MB_VAL_UNSUPPORTED_FC:
                    exception_code = MB_STATUS_ILLEGAL_FUNCTION;
                    break;
                case MB_VAL_CRC_ERROR:
                case MB_VAL_INVALID_LENGTH:
                    /* For these errors, we can't reliably send exception
                     * because frame structure may be invalid. Skip response. */
                    send_exception = 0;
                    break;

                case MB_VAL_READER_ERROR:
                    /* Reader failure is a local integration error, not a
                     * protocol error that may be returned to the master. */
                    send_exception = 0;
                    break;
                    
                case MB_VAL_WRONG_ADDRESS:
                    /* Frame is valid but not for us. Don't respond. */
                    send_exception = 0;
                    break;
                    
                default:
                    exception_code = MB_STATUS_SLAVE_DEVICE_FAILURE;
                    break;
            }
            
            /* Build exception response in output buffer if appropriate */
            if (send_exception) {
                build_exception_response(mb, validation.function_code, exception_code);
            }
            should_respond = send_exception;
        } else {
            /* Broadcast frame with validation error. Don't respond. */
            MB_STATS_INC(mb, broadcast_frames);
            should_respond = 0;
        }
    } else {
        /* Validation succeeded, dispatch handler */
#if defined(MB_FEATURE_REQUEST_HOOKS)
        post_request_pending = 1u;
#endif
        if (is_broadcast) {
            MB_STATS_INC(mb, broadcast_frames);
        }
#if defined(MB_FEATURE_STATS) && defined(MB_FEATURE_STATS_PER_FC)
        mb_stats_inc_validated_fc(mb, validation.function_code);
#endif
#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
        if (mb_find_custom_function(mb,
                                    validation.function_code,
                                    &custom_function) == 0) {
            is_custom_function = 1u;
            MB_STATS_INC(mb, custom_function_requests);
        }
#endif

        uint8_t skip_dispatch = 0u;
#if defined(MB_FEATURE_WRITE_GUARD) || defined(MB_FEATURE_EXTERNAL_BUSY)
        {
            uint8_t fc = validation.function_code;
            uint8_t writes_data = (uint8_t)(fc == MB_FC_WRITE_SINGLE_COIL ||
                fc == MB_FC_WRITE_SINGLE_REGISTER || fc == MB_FC_WRITE_MULTIPLE_COILS ||
                fc == MB_FC_WRITE_MULTIPLE_REGISTERS);
#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
            if (is_custom_function &&
                (custom_function.flags & MB_CUSTOM_FUNCTION_WRITES_DATA) != 0u) {
                writes_data = 1u;
            }
#endif
#if defined(MB_FEATURE_EXTERNAL_BUSY)
            if (mb->busy_reader && (mb->busy_scope == MB_BUSY_ALL || writes_data) &&
                mb->busy_reader(mb->busy_ctx)) {
                skip_dispatch = 1u;
#if defined(MB_FEATURE_REQUEST_HOOKS)
                post_request_pending = 0u;
#endif
                if (!is_broadcast) {
                    build_exception_response(mb, fc, MB_STATUS_SLAVE_DEVICE_BUSY);
                } else {
                    should_respond = 0;
                }
            }
#endif
#if defined(MB_FEATURE_WRITE_GUARD)
            if (!skip_dispatch && writes_data && mb->write_guard) {
                const MbWriteGuard* guard = mb->write_guard;
                if (guard->try_enter(guard->ctx)) {
                    acquired_guard = guard;
                } else {
                    skip_dispatch = 1u;
#if defined(MB_FEATURE_REQUEST_HOOKS)
                    post_request_pending = 0u;
#endif
                    if (!is_broadcast) {
                        build_exception_response(mb, fc, MB_STATUS_SLAVE_DEVICE_BUSY);
                    } else {
                        should_respond = 0;
                    }
                }
            }
#endif
        }
#endif
#if defined(MB_FEATURE_REQUEST_HOOKS)
        uint8_t hook_status = MB_STATUS_OK;
        if (!skip_dispatch && mb->pre_request_hook) {
            hook_status = mb_normalize_hook_exception(
                mb->pre_request_hook(mb, &validation, mb->pre_request_hook_ctx));
        }
        if (hook_status != MB_STATUS_OK) {
            skip_dispatch = 1u;
            MB_STATS_INC(mb, callback_errors);
            if (!is_broadcast) {
                build_exception_response(mb, validation.function_code, hook_status);
                should_respond = 1;
            } else {
                should_respond = 0;
            }
        }
#endif
        #if defined(MB_FEATURE_SERVICE_STATE)
        if (!skip_dispatch && mb->service_state != MB_SERVICE_STATE_NORMAL) {
            skip_dispatch = 1u;
            mb_log_service_state(mb, validation.function_code, mb->service_state);
            if (!is_broadcast) {
                build_exception_response(mb, validation.function_code, (uint8_t)mb->service_state);
                should_respond = 1;
            } else {
                should_respond = 0;
            }
        }
        #endif
        if (!skip_dispatch)
        {
        
        /* Dispatch by function code */
        switch (validation.function_code) {
#if !defined(MB_DISABLE_COILS)
            case MB_FC_READ_COILS:
                if (!is_broadcast) {
                    handle_fc1_read_coils(mb);
                }
                break;
#endif

#if !defined(MB_DISABLE_DISCRETE_INPUTS)
            case MB_FC_READ_DISCRETE_INPUTS:
                if (!is_broadcast) {
                    handle_fc2_read_discrete_inputs(mb);
                }
                break;
#endif

#if !defined(MB_DISABLE_HOLDING_REGS)
            case MB_FC_READ_HOLDING_REGISTERS:
                if (!is_broadcast) {
                    handle_fc3_read_holding_registers(mb);
                }
                break;
#endif

#if !defined(MB_DISABLE_INPUT_REGS)
            case MB_FC_READ_INPUT_REGISTERS:
                if (!is_broadcast) {
                    handle_fc4_read_input_registers(mb);
                }
                break;
#endif

#if !defined(MB_DISABLE_COILS)
            case MB_FC_WRITE_SINGLE_COIL:
                /* Handle write for both unicast and broadcast */
#if !defined(MB_DISABLE_BROADCAST)
                if (is_broadcast && !mb_broadcast_write_allowed(mb, MB_FC_WRITE_SINGLE_COIL)) {
                    break;
                }
#endif
                handle_write_coils(mb, MB_FC_WRITE_SINGLE_COIL);
                break;
#endif

#if !defined(MB_DISABLE_HOLDING_REGS)
            case MB_FC_WRITE_SINGLE_REGISTER:
                /* Handle write for both unicast and broadcast */
#if !defined(MB_DISABLE_BROADCAST)
                if (is_broadcast && !mb_broadcast_write_allowed(mb, MB_FC_WRITE_SINGLE_REGISTER)) {
                    break;
                }
#endif
                handle_write_registers(mb, MB_FC_WRITE_SINGLE_REGISTER);
                break;
#endif

#if !defined(MB_DISABLE_COILS)
            case MB_FC_WRITE_MULTIPLE_COILS:
                /* Handle write for both unicast and broadcast */
#if !defined(MB_DISABLE_BROADCAST)
                if (is_broadcast && !mb_broadcast_write_allowed(mb, MB_FC_WRITE_MULTIPLE_COILS)) {
                    break;
                }
#endif
                handle_write_coils(mb, MB_FC_WRITE_MULTIPLE_COILS);
                break;
#endif

#if !defined(MB_DISABLE_HOLDING_REGS)
            case MB_FC_WRITE_MULTIPLE_REGISTERS:
                /* Handle write for both unicast and broadcast */
#if !defined(MB_DISABLE_BROADCAST)
                if (is_broadcast && !mb_broadcast_write_allowed(mb, MB_FC_WRITE_MULTIPLE_REGISTERS)) {
                    break;
                }
#endif
                handle_write_registers(mb, MB_FC_WRITE_MULTIPLE_REGISTERS);
                break;
#endif

            default:
#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
                if (is_custom_function) {
                    (void)mb_dispatch_custom_function(mb,
                                                      &custom_function,
                                                      is_broadcast);
                    break;
                }
#endif
                /* Should not reach here (validation checks FC). */
                if (!is_broadcast) {
                    build_exception_response(mb, validation.function_code, MB_STATUS_ILLEGAL_FUNCTION);
                }
                break;
        }
        }
    }

    if (validation.status == MB_VAL_OK && mb->output_buffer_length > 0 && !mb_response_is_exception(mb)) {
        request_success = 1;
    }
    result.application_success = request_success ? 1u : 0u;
    if (mb_response_is_exception(mb)) {
        uint16_t fc_index = (uint16_t)(mb->pdu_offset + (mb_is_tcp_mode(mb) ? 0u : 1u));
        uint16_t exception_index = (uint16_t)(fc_index + 1u);
        if (exception_index < mb->output_buffer_length) {
            result.exception_code = mb->output_buffer[exception_index];
        }
    }

#if !defined(MB_FEATURE_POST_WRITE_HOOKS) && \
    !(defined(MB_FEATURE_ACCESS_TIMEOUT) && \
      (((MB_ACCESS_TIMEOUT_AUTO_REFRESH & MB_ACCESS_TIMEOUT_REFRESH_ON_READ) != 0u && MB_HAVE_READ_CATEGORIES) || \
       ((MB_ACCESS_TIMEOUT_AUTO_REFRESH & MB_ACCESS_TIMEOUT_REFRESH_ON_WRITE) != 0u && MB_HAVE_WRITE_CATEGORIES)))
    (void)request_success;
#endif

#if defined(MB_FEATURE_ACCESS_TIMEOUT) && \
    (((MB_ACCESS_TIMEOUT_AUTO_REFRESH & MB_ACCESS_TIMEOUT_REFRESH_ON_READ) != 0u && MB_HAVE_READ_CATEGORIES) || \
     ((MB_ACCESS_TIMEOUT_AUTO_REFRESH & MB_ACCESS_TIMEOUT_REFRESH_ON_WRITE) != 0u && MB_HAVE_WRITE_CATEGORIES))
    if (request_success) {
        switch (validation.function_code) {
#if (MB_ACCESS_TIMEOUT_AUTO_REFRESH & MB_ACCESS_TIMEOUT_REFRESH_ON_READ) != 0u && MB_HAVE_READ_CATEGORIES
#if !defined(MB_DISABLE_COILS)
            case MB_FC_READ_COILS:
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
            case MB_FC_READ_DISCRETE_INPUTS:
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
            case MB_FC_READ_HOLDING_REGISTERS:
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
            case MB_FC_READ_INPUT_REGISTERS:
#endif
                mb_refresh_read_access_timeout(mb);
                break;
#endif
#if (MB_ACCESS_TIMEOUT_AUTO_REFRESH & MB_ACCESS_TIMEOUT_REFRESH_ON_WRITE) != 0u && MB_HAVE_WRITE_CATEGORIES
#if !defined(MB_DISABLE_COILS)
            case MB_FC_WRITE_SINGLE_COIL:
            case MB_FC_WRITE_MULTIPLE_COILS:
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
            case MB_FC_WRITE_SINGLE_REGISTER:
            case MB_FC_WRITE_MULTIPLE_REGISTERS:
#endif
                mb_refresh_write_access_timeout(mb);
                break;
#endif
            default:
                break;
        }
    }
#endif
    
    /* ========================================================================
     * RESPONSE FINALIZATION AND TRANSMISSION
     * ======================================================================== */
    
    /* Build and send final response frame (add protocol-specific headers/trailers) */
    if (should_respond && mb->output_buffer_length > 0) {
        int8_t build_result;
        
        if (mb_is_tcp_mode(mb)) {
#if defined(MB_ENABLE_TCP)
            build_result = mb_build_tcp_response(mb);
#else
            build_result = -1;
#endif
        } else {
            build_result = mb_build_rtu_response(mb);
        }
        
        if (build_result == 0) {
            /* Response builder succeeded. Log any unicast TX-ready frame, then send when transport exists. */
            if (!is_broadcast && mb->output_buffer_length > 0) {
                result.response_length = mb->output_buffer_length;
                mb_log_frame_event(mb, MB_EVT_RESP_TX, MB_LOG_DIR_TX, mb->output_buffer, mb->output_buffer_length);
                if (mb->send_func) {
                    MbSendStatus send_status;
                    result.send_attempted = 1u;
                    send_status = mb->send_func(mb->output_buffer,
                                                mb->output_buffer_length,
                                                mb->send_ctx);
                    result.send_status = (send_status == MB_SEND_OK)
                        ? MB_SEND_OK
                        : MB_SEND_FAILED;
                    if (result.send_status == MB_SEND_OK) {
                        result.outcome = MB_PROCESS_RESPONSE_ACCEPTED;
                        MB_STATS_INC(mb, frames_sent);
                    } else {
                        result.outcome = MB_PROCESS_RESPONSE_REJECTED;
                    }
                }
            }
        } else {
            /* Response builder failed (buffer overflow), clear buffer */
            mb->output_buffer_length = 0;
        }
    }

#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    if (mb->post_write_pending_mask != (mb_post_mask_t)0u) {
        mb_run_post_write_handlers(mb);
    }
#endif

    if (is_broadcast) {
#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
        if (is_custom_function) {
            result.outcome = request_success
                ? MB_PROCESS_BROADCAST_APPLIED
                : MB_PROCESS_BROADCAST_REJECTED;
        } else
#endif
        {
        switch (validation.function_code) {
            case MB_FC_WRITE_SINGLE_COIL:
            case MB_FC_WRITE_SINGLE_REGISTER:
            case MB_FC_WRITE_MULTIPLE_COILS:
            case MB_FC_WRITE_MULTIPLE_REGISTERS:
                result.outcome = request_success
                    ? MB_PROCESS_BROADCAST_APPLIED
                    : MB_PROCESS_BROADCAST_REJECTED;
                break;
            default:
                result.outcome = MB_PROCESS_PROCESSED_NO_RESPONSE;
                break;
        }
        }
    } else if (validation.status == MB_VAL_INVALID_LENGTH ||
               validation.status == MB_VAL_CRC_ERROR ||
               validation.status == MB_VAL_WRONG_ADDRESS) {
        result.outcome = MB_PROCESS_IGNORED;
    } else if (result.outcome == MB_PROCESS_INTERNAL_ERROR &&
               validation.status == MB_VAL_OK &&
               !should_respond) {
        result.outcome = MB_PROCESS_PROCESSED_NO_RESPONSE;
    }
#if defined(MB_FEATURE_REQUEST_HOOKS)
    if (post_request_pending && mb->post_request_hook) {
        mb->post_request_hook(mb, &validation, mb->post_request_hook_ctx);
    }
#endif
#if defined(MB_FEATURE_WRITE_GUARD)
    if (acquired_guard) {
        acquired_guard->leave(acquired_guard->ctx);
    }
#endif
    
    /* ========================================================================
     * INPUT BUFFER CLEANUP (runs unconditionally if enabled)
     * ======================================================================== */
#if defined(MB_CLEAR_INPUT_AFTER_PROCESS)
    /* Clear input buffer (caller may also manage this) */
    if (mb->request_buffer && mb->request_buffer_length > 0) {
        memset(mb->request_buffer, 0, mb->request_buffer_length);
    }
#endif
    return result;
}

MbProcessResult mbProcessFrame(MbBase* mb, uint8_t* ucInData, uint16_t usLength)
{
    MbProcessResult result = {
        MB_PROCESS_INVALID_ARGUMENT,
        MB_VAL_NOT_RUN,
        MB_STATUS_OK,
        MB_SEND_NOT_ATTEMPTED,
        0u,
        0u,
        0u
    };
    if (!mb || !ucInData) {
        return result;
    }

    /* Compile-time opt-in makes aliasing/cleanup combinations checkable.
     * Reject partial overlap in every profile, and exact aliasing unless
     * explicitly enabled. Integer differences avoid pointer-order UB and
     * address-addition overflow. No request or application state is changed. */
    if (mb->output_buffer && usLength != 0u && mb->output_buffer_size != 0u) {
        uintptr_t in_addr = (uintptr_t)ucInData;
        uintptr_t out_addr = (uintptr_t)mb->output_buffer;
        uint8_t overlaps = in_addr >= out_addr
            ? (uint8_t)((in_addr - out_addr) < mb->output_buffer_size)
            : (uint8_t)((out_addr - in_addr) < usLength);
        if (overlaps) {
#if defined(MB_SHARED_FRAME_BUFFER)
            if (in_addr != out_addr || usLength > mb->output_buffer_size) {
                return result;
            }
#else
            return result;
#endif
        }
    }

    mb->request_buffer = ucInData;
    mb->request_buffer_length = usLength;
#if defined(MB_FEATURE_FRAME_READER)
    mb->request_reader = NULL;
    mb->request_reader_ctx = NULL;
    mb->request_reader_failed = 0u;
#endif

    return mb_process_bound_frame(mb);
}

#if defined(MB_FEATURE_FRAME_READER)
MbProcessResult mbProcessFrameFromReader(MbBase* mb,
                                         uint16_t frame_len,
                                         MbFrameReadFn read,
                                         void* ctx)
{
    MbProcessResult result = {
        MB_PROCESS_INVALID_ARGUMENT,
        MB_VAL_NOT_RUN,
        MB_STATUS_OK,
        MB_SEND_NOT_ATTEMPTED,
        0u,
        0u,
        0u
    };
    if (!mb || !read) {
        return result;
    }

    mb->request_buffer = NULL;
    mb->request_buffer_length = frame_len;
    mb->request_reader = read;
    mb->request_reader_ctx = ctx;
    mb->request_reader_failed = 0u;

    result = mb_process_bound_frame(mb);

    mb->request_reader = NULL;
    mb->request_reader_ctx = NULL;
    mb->request_reader_failed = 0u;
    return result;
}
#endif

/*
 * ============================================================================
 * END OF FILE
 * ============================================================================
 */
