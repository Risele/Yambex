/*
 * Register-table pipeline: FC3/FC4/FC6/FC16 storage, callbacks, validation,
 * type conversion, and descriptor-range execution.
 */

#include "yambex.h"
#include "yambex/mb_internal.h"
#include "yambex/mb_log.h"
#include <string.h>

static inline uint8_t mb_is_tcp_mode(const MbBase* mb)
{
#if !defined(MB_ENABLE_TCP)
    (void)mb;
    return 0u;
#else
    return (mb && mb->protocol_mode == MB_MODE_TCP) ? 1u : 0u;
#endif
}

static inline uint8_t* mb_out_ptr(MbBase* mb)
{
    if (!mb || !mb->output_buffer) {
        return NULL;
    }
    return mb->output_buffer + mb->pdu_offset;
}

static inline uint8_t mb_req_fc(MbBase* mb)
{
    int ok = 0;

    if (!mb || mb->request_pdu_offset == 0u ||
        mb->request_pdu_offset > mb->request_buffer_length) {
        return 0u;
    }
    return mb_req_read_u8(mb, (uint16_t)(mb->request_pdu_offset - 1u), &ok);
}

static inline uint16_t mb_coil_data_offset(MbBase* mb)
{
    return mb_is_tcp_mode(mb) ? 2u : 3u;
}

#if (MB_LOG_COMPILE_ERROR || MB_LOG_COMPILE_WARN) && \
    (MB_HAVE_REG_READ_CATEGORIES || MB_HAVE_REG_WRITE_CATEGORIES)
static uint8_t mb_reg_log_frame_slave_or_unit(const MbBase* mb,
                                               const uint8_t* frame,
                                               uint16_t length)
{
    if (!frame || length == 0u) {
        return 0u;
    }
    if (mb_is_tcp_mode(mb)) {
        return (length > 6u) ? frame[6] : 0u;
    }
    return frame[0];
}

static void mb_reg_log_policy_event(MbBase* mb,
                                    unsigned level,
                                    MB_LogEventId id,
                                    uint8_t fc,
                                    uint16_t address,
                                    uint16_t quantity)
{
    MB_LOG_EVT(level,
               id,
               mb_is_tcp_mode(mb) ? MB_MODE_TCP : MB_MODE_RTU,
               MB_LOG_DIR_RX,
               mb_reg_log_frame_slave_or_unit(mb,
                                               mb ? mb->request_buffer : NULL,
                                               mb ? mb->request_buffer_length : 0u),
               fc,
               address,
               quantity,
               mb ? mb->request_buffer : NULL,
               mb ? mb->request_buffer_length : 0u,
               0u,
               0u);
}

#define mb_log_evt(mb, fc, addr, count, id, level) \
    mb_reg_log_policy_event((mb), (level), (id), (fc), (addr), (count))
#else
#define mb_log_evt(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#if MB_LOG_COMPILE_ERROR
#define mb_log_callback_event(mb, id, fc, address, quantity) \
    mb_reg_log_policy_event((mb), MB_LOG_LVL_ERROR, (id), (fc), (address), (quantity))
#else
#define mb_log_callback_event(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#if MB_HAVE_REG_READ_CATEGORIES || MB_HAVE_REG_WRITE_CATEGORIES
static uint16_t mb_reg_scalar_words(MbDataType type)
{
    return mbDataTypeDefaultWordCount(type);
}

static uint8_t mb_reg_is_scalar_sequence(MbDataType type, uint16_t word_count)
{
    uint16_t scalar_words = mb_reg_scalar_words(type);

    if (scalar_words == 0u || word_count == 0u) {
        return 0u;
    }
    return (uint8_t)((word_count % scalar_words) == 0u ? 1u : 0u);
}
#endif

#if MB_HAVE_REG_WRITE_CATEGORIES && defined(MB_FEATURE_FULL_ACCESS_POLICY)
static uint8_t mb_reg_write_full_violation(MbDataType type,
                                           uint16_t item_start,
                                           uint16_t item_end,
                                           uint16_t overlap_start,
                                           uint16_t overlap_end)
{
    uint16_t item_len = (uint16_t)(item_end - item_start + 1u);
    uint16_t scalar_words = mb_reg_scalar_words(type);

    if (scalar_words != 0u && mb_reg_is_scalar_sequence(type, item_len)) {
        uint16_t start_offset = (uint16_t)(overlap_start - item_start);
        uint16_t end_offset_exclusive = (uint16_t)(overlap_end - item_start + 1u);

        return (uint8_t)(((start_offset % scalar_words) != 0u ||
                          (end_offset_exclusive % scalar_words) != 0u) ? 1u : 0u);
    }

    return (uint8_t)((item_len > 1u &&
                      (overlap_start > item_start || overlap_end < item_end)) ? 1u : 0u);
}
#endif

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE) && MB_HAVE_REG_WRITE_CATEGORIES
static uint8_t mb_has_reg_validation_range(const MbRegValidationTableInfo* validations,
                                           uint16_t* cursor, const MbHoldingRegItem* item,
                                           uint16_t first_addr,
                                           uint16_t reg_count)
{
    uint16_t req_end;
    uint16_t i;

    if (!validations || !validations->items || reg_count == 0u) {
        return 0u;
    }

    uint16_t search_start = MB_ITEM_ADDR(*item);
    uint16_t width = mb_reg_scalar_words(MB_ITEM_TYPE(*item));
    if (width && MB_ITEM_LEN(*item) % width == 0u) {
        search_start = (uint16_t)(first_addr - (first_addr - search_start) % width);
    }
    req_end = (uint16_t)(first_addr + reg_count - 1u);
    i = mb_validation_start(validations->items, validations->count, sizeof(*validations->items),
                            validations->max_span, search_start, cursor);
    for (; i < validations->count; i++) {
        MbRegValidationRule rule;
        uint16_t rule_end;

        MB_TABLE_READ(rule, validations->items, i);
        if (rule.first_addr > req_end) {
            break;
        }
        rule_end = (uint16_t)(rule.first_addr + rule.reg_count - 1u);
        if (rule_end >= search_start) {
            return 1u;
        }
    }

    return 0u;
}
#endif


#if defined(MB_FEATURE_ACCESS_CONTROL) && \
    (MB_HAVE_REG_WRITE_CATEGORIES || (!defined(MB_DISABLE_READ_ACCESS_SPECIFIER) && MB_HAVE_REG_READ_CATEGORIES))
static MbAccessLevel mb_find_reg_access_range(const MbRegAccessTableInfo* access,
                                              uint16_t first_addr,
                                              uint16_t reg_count,
                                              uint8_t write_access)
{
    MbAccessLevel required = (MbAccessLevel)0u;
    uint16_t req_end;
    uint16_t i;

    if (!access || !access->items || reg_count == 0u) {
        return (MbAccessLevel)0u;
    }

    req_end = (uint16_t)(first_addr + reg_count - 1u);
    i = mb_find_first_range_rule(access->items,
                                 access->count,
                                 (uint16_t)sizeof(MbRegAccessRule),
                                 first_addr);
    for (; i < access->count; i++) {
        MbRegAccessRule rule;
        uint16_t rule_end;
        MbAccessLevel level;

        MB_TABLE_READ(rule, access->items, i);
        if (rule.first_addr > req_end) {
            break;
        }
        rule_end = (uint16_t)(rule.first_addr + rule.reg_count - 1u);
        if (rule_end < first_addr) {
            continue;
        }

        level = write_access ? MB_REG_ACCESS_WRITE(rule.access) : MB_REG_ACCESS_READ(rule.access);
        if (level > required) {
            required = level;
        }
    }

    return required;
}
#endif

#if defined(MB_FEATURE_POST_WRITE_HOOKS) && MB_HAVE_REG_WRITE_CATEGORIES
static void mb_accumulate_post_write_reg_range(MbBase* mb,
                                               uint16_t first_addr,
                                               uint16_t reg_count)
{
    const MbRegPostWriteTableInfo* rules;
    uint16_t req_end;
    uint16_t i;

    if (!mb || !mb->reg_map || reg_count == 0u) {
        return;
    }

    rules = &mb->reg_map->holding_reg_post_writes;
    if (!rules->items || rules->count == 0u) {
        return;
    }

    if (!mb_u16_range_end(first_addr, reg_count, &req_end)) {
        return;
    }

    i = mb_find_first_range_rule(rules->items,
                                 rules->count,
                                 (uint16_t)sizeof(MbRegPostWriteRule),
                                 first_addr);
    for (; i < rules->count; i++) {
        MbRegPostWriteRule rule;
        uint16_t rule_end;

        MB_TABLE_READ(rule, rules->items, i);
        if (!mb_u16_range_end(rule.first_addr, rule.reg_count, &rule_end)) {
            continue;
        }
        if (rule.first_addr > req_end) {
            break;
        }
        if (rule_end < first_addr) {
            continue;
        }

        mb->post_write_pending_mask |= rule.post_mask;
    }
}

#else
#define mb_accumulate_post_write_reg_range(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

/**
 * @brief Writes one register word into response payload.
 *
 * mbWriteRegisterToResponse - Write a single 16-bit register to response buffer.
 * @param mb Pointer to Modbus instance context.
 * @param index Zero-based element index.
 * @param value Value to read/write or compare.
 */
void mbWriteRegisterToResponse(MbBase* mb, uint16_t index, uint16_t value)
{
    /* Thin wrapper for single-register writes. */
    mbWriteRegistersToResponse(mb, index, &value, 1u);
}
/**
 * @brief Writes multiple register words into response payload.
 *
 * mbWriteRegistersToResponse - Write one or more 16-bit registers to response buffer.
 *
 * Writes register data to the response buffer in big-endian byte order (Modbus standard).
 *
 * Used by callbacks handling FC 3/4 (read holding/input registers) to build
 * the response payload. For write operations, use mbReadRegisterFromRequest().
 *
 * Response format for FC 3/4:
 * [address][function_code][byte_count][register_data_bytes...]
 *
 * Each register is 2 bytes in big-endian order.
 *
 * PARAMETERS:
 * mb     - Pointer to MbBase instance
 * start  - Starting register index in response
 * data   - Pointer to array of 16-bit values
 * length - Number of registers to write
 * @param mb Pointer to Modbus instance context.
 * @param start Start index/address in table or buffer.
 * @param data Pointer to source or destination data buffer.
 * @param length Number of elements or bytes to process.
 */
void mbWriteRegistersToResponse(MbBase* mb, uint16_t start, const uint16_t* data, uint16_t length)
{
    /* Bulk write register words in Modbus big-endian order.
     *
     * CRITICAL FIX: Use 32-bit intermediate to detect arithmetic overflow.
     * If start + i is large (e.g., 65535), then (start + i) * 2 would overflow uint16_t.
     * We calculate target position using 32-bit math to prevent wrap-around.
     */
    if (!mb || !data || !mb->output_buffer) {
        return;
    }

    uint8_t* out = mb_out_ptr(mb);
    if (!out) {
        return; /* CRIT-003: Buffer pointer is NULL, cannot proceed */
    }
    uint16_t data_start_offset = mb_coil_data_offset(mb);

    for (uint16_t i = 0; i < length; i++) {
        uint16_t index;
        uint16_t index_bytes;
        uint16_t value = data[i];
        uint16_t target_rel;
        uint16_t target_abs;

        if (!mb_u16_add_with_limit(start, i, UINT16_MAX, &index) ||
            index > (uint16_t)(UINT16_MAX / 2u)) {
            return; /* Buffer overflow protection */
        }
        index_bytes = (uint16_t)(index * 2u);
        if (mb->output_buffer_size < 2u ||
            !mb_u16_add_with_limit(data_start_offset, index_bytes, UINT16_MAX, &target_rel) ||
            !mb_u16_add_with_limit(mb->pdu_offset,
                                   target_rel,
                                   (uint16_t)(mb->output_buffer_size - 2u),
                                   &target_abs)) {
            return;
        }

        /* Extend buffer with zeros if needed */
        while (mb->output_buffer_length <= target_abs + 1) {
            if (mb->output_buffer_length >= mb->output_buffer_size) {
                return; /* Prevent buffer overflow during extend */
            }
            mb->output_buffer[mb->output_buffer_length++] = 0;
        }

        /* Write in big-endian byte order (Modbus standard) */
        out[target_rel] = (value >> 8) & 0xFF;
        out[target_rel + 1] = value & 0xFF;
    }
}

/**
 * @brief Reads single register word from request payload by word index.
 *
 * mbReadRegisterFromRequest - Read a single register value from the request.
 *
 * Used by callbacks handling FC 6/16 (write registers) to extract register
 * values from the request payload.
 *
 * Request format for FC 6/16:
 * [address][function_code][start_addr_hi][start_addr_lo]
 * [count_hi][count_lo][byte_count][register_data...]
 *
 * Register data starts at byte 6 (0-indexed), 2 bytes per register.
 * @param mb Pointer to Modbus instance context.
 * @param index Zero-based element index.
 * @return Requested register value; 0 on invalid read.
 */
uint16_t mbReadRegisterFromRequest(MbBase* mb, uint16_t index)
{
    /* Read one register word from request payload (write registers). */
    if (!mb) {
        return 0;
    }
    uint8_t fc = mb_req_fc(mb);
    uint16_t data_byte_abs;
    uint16_t index_bytes;
    int ok = 0;

    if (fc == MB_FC_WRITE_SINGLE_REGISTER) {
        /* FC6: value is at offset 2 (start_hi,start_lo,value_hi,value_lo) */
        if (!mb_u16_add_with_limit(mb->request_pdu_offset,
                                   2u,
                                   UINT16_MAX,
                                   &data_byte_abs)) {
            return 0u;
        }
    } else {
        /* FC16: register data relative to PDU starts at offset 5 */
        if (index > (uint16_t)(UINT16_MAX / 2u)) {
            return 0u;
        }
        index_bytes = (uint16_t)(index * 2u);
        if (!mb_u16_add_with_limit(mb->request_pdu_offset,
                                   5u,
                                   UINT16_MAX,
                                   &data_byte_abs) ||
            !mb_u16_add_with_limit(data_byte_abs,
                                   index_bytes,
                                   UINT16_MAX,
                                   &data_byte_abs)) {
            return 0u;
        }
    }

    return mb_req_read_u16(mb, data_byte_abs, &ok);
}

/**
 * @brief Returns writable value_ptr pointer for a register item.
 * @param item Input parameter.
 * @return writable value_ptr pointer for a register item.
 */
#if MB_HAVE_REG_WRITE_CATEGORIES
static void* mb_reg_value_ptr_write_ptr(const MbHoldingRegItem* item)
{
    if (!item) {
        return NULL;
    }
    return (void*)MB_ITEM_VALUE_PTR(*item);
}
#endif


#if MB_HAVE_REG_WRITE_CATEGORIES && \
    (MB_RUNTIME_REG_VALIDATION_RANGE || MB_RUNTIME_REG_VALIDATION_LIST || MB_RUNTIME_REG_VALIDATION_MASK)
static uint8_t mb_normalize_validation_exception(uint8_t code);
#endif
#if MB_HAVE_REG_WRITE_CATEGORIES
uint16_t mb_get_req_reg_word(MbBase* mb, uint8_t fc, uint16_t index, int* ok);
#endif


/**
 * @brief Checks whether requested address range exceeds table outer bounds.
 * @param tbl Pointer to table metadata/descriptor.
 * @param addr Modbus start address.
 * @param count Number of coils/registers to process.
 * @return Non-zero when requested range is outside table bounds; otherwise 0.
 */
#if MB_HAVE_READ_CATEGORIES || MB_HAVE_WRITE_CATEGORIES
int mb_outer_range_violation(const MbTableInfo* tbl, uint16_t addr, uint16_t count)
{
    uint16_t end;

    /* Quick bounds check for requested range before item-level validation. */
    if (!tbl || tbl->count == 0) {
        return 1;
    }
    if (count == 0) {
        return 1;
    }
    if (addr < tbl->min_addr) {
        return 1;
    }
    if (!mb_u16_range_end(addr, count, &end) || end > tbl->max_addr) {
        return 1;
    }
    return 0;
}
#endif

/**
 * @brief Initializes native staging buffer and applies string padding rules.
 * @param type Declared data or bitfield type.
 * @param buffer Input parameter.
 * @param word_count Input parameter.
 */
#if MB_HAVE_REG_READ_CATEGORIES || MB_HAVE_REG_WRITE_CATEGORIES
static void mb_fill_native_value_buffer(MbDataType type, uint8_t* buffer, uint16_t word_count)
{
    uint8_t fill = (type == MB_TYPE_STRING) ? (uint8_t)MB_STRING_PAD_CHAR : 0u;

    memset(buffer, fill, (size_t)(word_count * 2u));
}
#endif

/**
 * @brief Copies register storage value into native-endian staging buffer.
 * @param type Declared data or bitfield type.
 * @param storage Input parameter.
 * @param native_bytes Input parameter.
 * @param word_count Input parameter.
 * @return 0 on success, -1 on invalid arguments.
 */
#if MB_HAVE_REG_READ_CATEGORIES || MB_HAVE_REG_WRITE_CATEGORIES
static int mb_copy_storage_to_native_bytes(MbDataType type,
                                           const void* storage,
                                           uint8_t* native_bytes,
                                           uint16_t word_count)
{
    uint16_t value_bytes;
    uint16_t total_bytes;

    if (!storage || !native_bytes || word_count == 0u || word_count > MB_MAX_REGS_PER_REQ) {
        return -1;
    }

    total_bytes = (uint16_t)(word_count * 2u);
    value_bytes = mbDataTypeValueByteCount(type, word_count);
    if (value_bytes > total_bytes) {
        return -1;
    }

    mb_fill_native_value_buffer(type, native_bytes, word_count);

    if (type == MB_TYPE_STRING) {
        const uint8_t* src = (const uint8_t*)storage;
        uint16_t copy_len = 0u;

        /* Prefill is intentional: bytes after the first NUL stay padded with
         * MB_STRING_PAD_CHAR in the staging buffer.
         */
        while (copy_len < total_bytes && src[copy_len] != '\0') {
            native_bytes[copy_len] = src[copy_len];
            copy_len++;
        }
    } else {
        memcpy(native_bytes, storage, value_bytes);
    }

    return 0;
}
#endif

/**
 * @brief Converts native staging bytes to Modbus wire order.
 * @param type Declared data or bitfield type.
 * @param bytes Input parameter.
 * @param word_count Input parameter.
 * @return 0 on success, -1 on unsupported conversion.
 */
#if MB_HAVE_REG_READ_CATEGORIES || MB_HAVE_REG_WRITE_CATEGORIES
static int mb_native_bytes_to_wire_bytes(MbDataType type, uint8_t* bytes, uint16_t word_count)
{
    if (!bytes || word_count == 0u || word_count > MB_MAX_REGS_PER_REQ) {
        return -1;
    }

    /* Keep the legacy helper call so one-release-cycle project headers that
     * replace yambex_data_types.h continue to compile.
     */
    return mbDataTypeByteswap(type, bytes, word_count);
}
#endif

/**
 * @brief Converts Modbus wire bytes to native staging order.
 * @param type Declared register data type.
 * @param bytes Mutable staging buffer.
 * @param word_count Number of Modbus registers in the value.
 * @return 0 on success, -1 on unsupported conversion.
 */
#if MB_HAVE_REG_WRITE_CATEGORIES
static int mb_wire_bytes_to_native_bytes(MbDataType type, uint8_t* bytes, uint16_t word_count)
{
    if (!bytes || word_count == 0u || word_count > MB_MAX_REGS_PER_REQ) {
        return -1;
    }

#if defined(YAMBEX_USER_TYPES_HEADER)
    return mbDataTypeFromWire(type, bytes, word_count);
#else
    /* Built-ins and legacy custom headers use reversible byteswap codecs. */
    return mbDataTypeByteswap(type, bytes, word_count);
#endif
}
#endif

/**
 * @brief Writes native staging bytes back to item storage with type-aware conversion.
 * @param type Declared data or bitfield type.
 * @param native_bytes Input parameter.
 * @param word_count Input parameter.
 * @param storage Input parameter.
 * @return 0 on success, -1 on invalid arguments.
 */
#if MB_HAVE_REG_WRITE_CATEGORIES
static int mb_write_native_bytes_to_storage(MbDataType type,
                                            const uint8_t* native_bytes,
                                            uint16_t word_count,
                                            void* storage)
{
    uint16_t value_bytes;

    if (!storage || !native_bytes || word_count == 0u || word_count > MB_MAX_REGS_PER_REQ) {
        return -1;
    }

    value_bytes = mbDataTypeValueByteCount(type, word_count);
    if (value_bytes > (uint16_t)(word_count * 2u)) {
        return -1;
    }

    if (type == MB_TYPE_STRING) {
        memcpy(storage, native_bytes, (size_t)(word_count * 2u));
    } else {
        memcpy(storage, native_bytes, value_bytes);
    }

    return 0;
}
#endif

#if MB_HAVE_REG_WRITE_CATEGORIES && MB_RUNTIME_REG_VALIDATION_RANGE
static int mb_extract_signed_reg_value(const uint8_t* native_bytes,
                                       MbDataType type,
                                       int64_t* out_value)
{
    if (!native_bytes || !out_value) {
        return -1;
    }

    switch (type) {
        case MB_TYPE_INT8: {
            int8_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = (int64_t)value;
            return 0;
        }
        case MB_TYPE_INT16: {
            int16_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = (int64_t)value;
            return 0;
        }
        case MB_TYPE_INT32_ABCD:
        case MB_TYPE_INT32_BADC:
        case MB_TYPE_INT32_CDAB:
        case MB_TYPE_INT32_DCBA: {
            int32_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = (int64_t)value;
            return 0;
        }
#if (MB_LONGEST_TYPE_BYTES >= 8u)
        case MB_TYPE_INT64_ABCDEFGH:
        case MB_TYPE_INT64_BADCFEHG:
        case MB_TYPE_INT64_GHEFCDAB:
        case MB_TYPE_INT64_HGFEDCBA: {
            int64_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = value;
            return 0;
        }
#endif
        default:
            return -1;
    }
}
#endif

#if MB_HAVE_REG_WRITE_CATEGORIES && MB_RUNTIME_REG_VALIDATION_RANGE
static int mb_extract_unsigned_reg_value(const uint8_t* native_bytes,
                                         MbDataType type,
                                         uint64_t* out_value)
{
    if (!native_bytes || !out_value) {
        return -1;
    }

    switch (type) {
        case MB_TYPE_UINT8: {
            uint8_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = (uint64_t)value;
            return 0;
        }
        case MB_TYPE_UINT16: {
            uint16_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = (uint64_t)value;
            return 0;
        }
        case MB_TYPE_UINT32_ABCD:
        case MB_TYPE_UINT32_BADC:
        case MB_TYPE_UINT32_CDAB:
        case MB_TYPE_UINT32_DCBA: {
            uint32_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = (uint64_t)value;
            return 0;
        }
#if (MB_LONGEST_TYPE_BYTES >= 8u)
        case MB_TYPE_UINT64_ABCDEFGH:
        case MB_TYPE_UINT64_BADCFEHG:
        case MB_TYPE_UINT64_GHEFCDAB:
        case MB_TYPE_UINT64_HGFEDCBA: {
            uint64_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = value;
            return 0;
        }
#endif
        default:
            return -1;
    }
}
#endif

#if MB_HAVE_REG_WRITE_CATEGORIES && MB_RUNTIME_REG_VALIDATION_MASK
static int mb_extract_reg_mask_bits(const uint8_t* native_bytes,
                                    MbDataType type,
                                    uint64_t* out_value,
                                    uint64_t* out_width_mask)
{
    if (!native_bytes || !out_value || !out_width_mask) {
        return -1;
    }

    switch (type) {
        case MB_TYPE_UINT8:
        case MB_TYPE_INT8: {
            uint8_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = (uint64_t)value;
            *out_width_mask = 0xFFu;
            return 0;
        }
        case MB_TYPE_UINT16:
        case MB_TYPE_INT16: {
            uint16_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = (uint64_t)value;
            *out_width_mask = 0xFFFFu;
            return 0;
        }
        case MB_TYPE_UINT32_ABCD:
        case MB_TYPE_UINT32_BADC:
        case MB_TYPE_UINT32_CDAB:
        case MB_TYPE_UINT32_DCBA:
        case MB_TYPE_INT32_ABCD:
        case MB_TYPE_INT32_BADC:
        case MB_TYPE_INT32_CDAB:
        case MB_TYPE_INT32_DCBA: {
            uint32_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = (uint64_t)value;
            *out_width_mask = 0xFFFFFFFFull;
            return 0;
        }
#if (MB_LONGEST_TYPE_BYTES >= 8u)
        case MB_TYPE_UINT64_ABCDEFGH:
        case MB_TYPE_UINT64_BADCFEHG:
        case MB_TYPE_UINT64_GHEFCDAB:
        case MB_TYPE_UINT64_HGFEDCBA:
        case MB_TYPE_INT64_ABCDEFGH:
        case MB_TYPE_INT64_BADCFEHG:
        case MB_TYPE_INT64_GHEFCDAB:
        case MB_TYPE_INT64_HGFEDCBA: {
            uint64_t value;
            memcpy(&value, native_bytes, sizeof(value));
            *out_value = value;
            *out_width_mask = 0xFFFFFFFFFFFFFFFFull;
            return 0;
        }
#endif
        default:
            return -1;
    }
}
#endif

#if MB_HAVE_REG_WRITE_CATEGORIES && \
    (MB_RUNTIME_REG_VALIDATION_RANGE || MB_RUNTIME_REG_VALIDATION_LIST || MB_RUNTIME_REG_VALIDATION_MASK)
static uint8_t mb_normalize_validation_exception(uint8_t code)
{
    return (code == (uint8_t)MB_STATUS_SLAVE_DEVICE_FAILURE)
        ? (uint8_t)MB_STATUS_SLAVE_DEVICE_FAILURE
        : (uint8_t)MB_STATUS_ILLEGAL_DATA_VALUE;
}
#endif

#if MB_HAVE_REG_WRITE_CATEGORIES || MB_HAVE_BIT_WRITE_CATEGORIES
uint8_t mb_map_setter_error_to_exception(int setter_result)
{
    if (setter_result == MB_SETTER_EXC_SLAVE_DEVICE_FAILURE) {
        return (uint8_t)MB_STATUS_SLAVE_DEVICE_FAILURE;
    }
    if (setter_result == MB_SETTER_EXC_ILLEGAL_DATA_VALUE) {
        return (uint8_t)MB_STATUS_ILLEGAL_DATA_VALUE;
    }
    return (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE;
}
#endif


#if MB_HAVE_REG_WRITE_CATEGORIES && MB_RUNTIME_REG_VALIDATION_USER
static int mb_call_reg_value_validator(MbRegValueValidator validator,
                                       const MbHoldingRegItem* item,
                                       const MbValue* native_value,
                                       uint16_t descriptor_addr,
                                       uint16_t word_count,
                                       void* user_ctx)
{
    MbRegValidationContext validation_ctx;
    int validation_status;

    if (!validator || !item || !native_value) {
        return -1;
    }

    validation_ctx.descriptor_addr = descriptor_addr;
    validation_ctx.item_addr = MB_ITEM_ADDR(*item);
    validation_ctx.offset = (uint16_t)(MB_ITEM_ADDR(*item) - descriptor_addr);
    validation_ctx.type = MB_ITEM_TYPE(*item);
    validation_ctx.word_count = word_count;
    validation_ctx.value = native_value;
    validation_ctx.user_ctx = user_ctx;

    validation_status = validator(&validation_ctx);
    if (validation_status != 0) {
        return (int)mb_map_setter_error_to_exception(validation_status);
    }
    return 0;
}
#endif

#if MB_HAVE_REG_WRITE_CATEGORIES && MB_RUNTIME_REG_VALUE_VALIDATION
static int mb_validate_reg_item_descriptor(const MbHoldingRegItem* item,
                                           const MbValidationCheck* validation,
                                           const MbValue* native_value,
                                           uint16_t descriptor_addr,
                                           void* user_ctx)
{
    MbDataType type;
    uint16_t word_count;
    uint16_t value_bytes;
    uint8_t validation_kind;
    const uint8_t* native_bytes;

    if (!item || !native_value) {
        return -1;
    }
    native_bytes = (const uint8_t*)(const void*)native_value;

    if (!validation) {
        return 0;
    }

    validation_kind = MB_VALIDATION_KIND(*validation);
    if (validation_kind == MB_CHECK_NONE) {
        return 0;
    }
    type = MB_ITEM_TYPE(*item);
    word_count = MB_ITEM_LEN(*item);
    if (word_count == 0u || word_count > MB_MAX_REGS_PER_REQ) {
        return -1;
    }

    value_bytes = mbDataTypeValueByteCount(type, word_count);
    if (value_bytes == 0u || value_bytes > (uint16_t)(word_count * 2u)) {
        return -1;
    }
#if !MB_RUNTIME_REG_VALIDATION_USER
    (void)descriptor_addr;
    (void)user_ctx;
#endif

    switch ((MbValidationCheckType)validation_kind) {
#if MB_RUNTIME_REG_VALIDATION_RANGE
        case MB_CHECK_RANGE: {
            int64_t signed_value;
            uint64_t unsigned_value;
            uint8_t validation_exc = mb_normalize_validation_exception(MB_VALIDATION_ERROR(*validation));

            if (mb_extract_signed_reg_value(native_bytes, type, &signed_value) == 0) {
                if (validation->payload.range.s.minv > validation->payload.range.s.maxv) {
                    return -1;
                }
                if (MB_VALIDATION_RANGE_MINV_OPEN(*validation) ?
                        (signed_value <= validation->payload.range.s.minv) :
                        (signed_value < validation->payload.range.s.minv)) {
                    return (int)validation_exc;
                }
                if (MB_VALIDATION_RANGE_MAXV_OPEN(*validation) ?
                        (signed_value >= validation->payload.range.s.maxv) :
                        (signed_value > validation->payload.range.s.maxv)) {
                    return (int)validation_exc;
                }
                return 0;
            }

            if (mb_extract_unsigned_reg_value(native_bytes, type, &unsigned_value) == 0) {
                if (validation->payload.range.u.minv > validation->payload.range.u.maxv) {
                    return -1;
                }
                if (MB_VALIDATION_RANGE_MINV_OPEN(*validation) ?
                        (unsigned_value <= validation->payload.range.u.minv) :
                        (unsigned_value < validation->payload.range.u.minv)) {
                    return (int)validation_exc;
                }
                if (MB_VALIDATION_RANGE_MAXV_OPEN(*validation) ?
                        (unsigned_value >= validation->payload.range.u.maxv) :
                        (unsigned_value > validation->payload.range.u.maxv)) {
                    return (int)validation_exc;
                }
                return 0;
            }

            if (mbDataTypeIsFloat(type)) {
                float value;

                const float lower = validation->payload.range.f.minv;
                const float upper = validation->payload.range.f.maxv;
                memcpy(&value, native_bytes, sizeof(value));
                if (!(lower <= upper)) {
                    return -1;
                }
                if (!(MB_VALIDATION_RANGE_MINV_OPEN(*validation) ? value > lower : value >= lower) ||
                    !(MB_VALIDATION_RANGE_MAXV_OPEN(*validation) ? value < upper : value <= upper)) {
                    return (int)validation_exc;
                }
                return 0;
            }

            return -1;
        }
#endif
#if MB_RUNTIME_REG_VALIDATION_LIST
        case MB_CHECK_LIST: {
            const uint8_t* list_bytes;
            const MbValidationList* list;
            uint16_t i;
            uint8_t validation_exc = mb_normalize_validation_exception(MB_VALIDATION_ERROR(*validation));

            list = validation->payload.list;
            if (!list || !list->values || list->count == 0u) {
                return -1;
            }
            if (list->item_size != value_bytes) {
                return -1;
            }

            list_bytes = (const uint8_t*)list->values;
            for (i = 0u; i < list->count; i++) {
                const uint8_t* entry = list_bytes + ((size_t)i * list->item_size);
                if (memcmp(entry, native_bytes, value_bytes) == 0) {
                    return 0;
                }
            }
            return (int)validation_exc;
        }
#endif
#if MB_RUNTIME_REG_VALIDATION_MASK
        case MB_CHECK_MASK: {
            uint64_t value_bits;
            uint64_t width_mask;
            uint64_t forbidden_bits;
            uint8_t validation_exc = mb_normalize_validation_exception(MB_VALIDATION_ERROR(*validation));

            if (mb_extract_reg_mask_bits(native_bytes, type, &value_bits, &width_mask) != 0) {
                return -1;
            }

            forbidden_bits = width_mask & ~validation->payload.mask;
            if ((value_bits & forbidden_bits) != 0u) {
                return (int)validation_exc;
            }
            return 0;
        }
#endif
#if MB_RUNTIME_REG_VALIDATION_USER
        case MB_CHECK_USER:
            return mb_call_reg_value_validator(validation->payload.value_validator,
                                               item,
                                               native_value,
                                               descriptor_addr,
                                               word_count,
                                               user_ctx);
#endif
        case MB_CHECK_NONE:
            return 0;
        default:
            return -1;
    }
}

static int mb_validate_reg_item_all_rules(const MbRegValidationTableInfo* validations,
                                          uint16_t* cursor,
                                          const MbHoldingRegItem* item,
                                          const MbValue* native_value,
                                          uint16_t descriptor_addr,
                                          void* user_ctx)
{
    uint16_t i;
    uint16_t addr;

    if (!item || !native_value) {
        return -1;
    }
    if (!validations || !validations->items) {
        return 0;
    }

    addr = MB_ITEM_ADDR(*item);
    i = mb_validation_start(validations->items, validations->count, sizeof(*validations->items),
                            validations->max_span, addr, cursor);
    for (; i < validations->count; i++) {
        MbRegValidationRule rule;
        uint16_t end;

        MB_TABLE_READ(rule, validations->items, i);
        if (addr < rule.first_addr) {
            break;
        }
        end = (uint16_t)(rule.first_addr + rule.reg_count - 1u);
        if (addr <= end) {
            int validation_status = mb_validate_reg_item_descriptor(item,
                                                                    &rule.validation,
                                                                    native_value,
                                                                    descriptor_addr,
                                                                    user_ctx);
            if (validation_status != 0) {
                return validation_status;
            }
        }
    }

    return 0;
}
#endif

/**
 * @brief Returns pointer to internal staging buffer if requested size fits configured limit.
 * @param mb Pointer to Modbus instance context.
 * @param bytes_needed Input parameter.
 * @param out_bytes Input parameter.
 * @return pointer to internal staging buffer if requested size fits configured limit.
 */
#if MB_HAVE_REG_READ_CATEGORIES || MB_HAVE_REG_WRITE_CATEGORIES
static uint8_t* mb_value_bytes(MbValue* value)
{
    return (uint8_t*)(void*)value;
}

static int mb_get_reg_stage_value(MbBase* mb,
                                  uint16_t bytes_needed,
                                  MbValue** out_value)
{
    if (!mb || !out_value || bytes_needed == 0u) {
        return -1;
    }

    if (bytes_needed > MB_LONGEST_TYPE_BYTES) {
        return -1;
    }

    *out_value = &mb->stage_value;
    return 0;
}
#endif

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED) && MB_HAVE_REG_WRITE_CATEGORIES
static uint8_t* mb_buffered_reg_native_slot(MbBase* mb,
                                            uint16_t value_addr,
                                            uint16_t req_start,
                                            uint16_t byte_count)
{
    uint16_t addr_delta;
    uint16_t byte_delta;
    uint16_t slot;

    if (!mb || byte_count == 0u) {
        return NULL;
    }
    addr_delta = (value_addr >= req_start)
        ? (uint16_t)(value_addr - req_start)
        : (uint16_t)(req_start - value_addr);
    if (addr_delta > (uint16_t)(UINT16_MAX / 2u)) {
        return NULL;
    }
    byte_delta = (uint16_t)(addr_delta * 2u);
    if (value_addr >= req_start) {
        if (!mb_u16_add_with_limit((uint16_t)MB_WRITE_TRANSACTION_REGISTER_PAYLOAD_OFFSET,
                                   byte_delta,
                                   (uint16_t)sizeof(mb->write_transaction_window),
                                   &slot)) {
            return NULL;
        }
    } else {
        if (byte_delta > (uint16_t)MB_WRITE_TRANSACTION_REGISTER_PAYLOAD_OFFSET) {
            return NULL;
        }
        slot = (uint16_t)((uint16_t)MB_WRITE_TRANSACTION_REGISTER_PAYLOAD_OFFSET - byte_delta);
    }
    if (
        slot > (uint16_t)sizeof(mb->write_transaction_window) ||
        byte_count > (uint16_t)(sizeof(mb->write_transaction_window) - slot)) {
        return NULL;
    }
    return &mb->write_transaction_window[slot];
}

static int mb_buffered_stage_reg_native(MbBase* mb,
                                        uint16_t value_addr,
                                        uint16_t req_start,
                                        const uint8_t* native_bytes,
                                        uint16_t byte_count)
{
    uint8_t* slot = mb_buffered_reg_native_slot(mb,
                                                value_addr,
                                                req_start,
                                                byte_count);
    if (!slot || !native_bytes) {
        return -1;
    }
    memcpy(slot, native_bytes, byte_count);
    return 0;
}
#endif

typedef struct {
    uint16_t addr;
    mb_reg_len_t len;
    MbDataType type;
    const void* value_ptr;
    MbGetter getter;
} MbReadableRegView;

#if MB_HAVE_REG_READ_CATEGORIES
static void mb_make_holding_reg_read_view(const MbHoldingRegItem* item, MbReadableRegView* view)
{
    if (!item || !view) {
        return;
    }

    view->addr = MB_ITEM_ADDR(*item);
    view->len = MB_ITEM_LEN(*item);
    view->type = MB_ITEM_TYPE(*item);
    view->value_ptr = MB_ITEM_VALUE_PTR(*item);
    view->getter = MB_ITEM_GETTER(*item);
}
#endif

#if MB_HAVE_REG_READ_CATEGORIES
static void mb_make_input_reg_read_view(const MbInputRegItem* item, MbReadableRegView* view)
{
    if (!item || !view) {
        return;
    }

    view->addr = MB_IREG_ITEM_ADDR(*item);
    view->len = MB_IREG_ITEM_LEN(*item);
    view->type = MB_IREG_ITEM_TYPE(*item);
    view->value_ptr = MB_IREG_ITEM_VALUE_PTR(*item);
    view->getter = MB_IREG_ITEM_GETTER(*item);
}
#endif

#if MB_HAVE_REG_READ_CATEGORIES
static int mb_reg_element_wire_bytes(MbBase* mb,
                                     const MbReadableRegView* view,
                                     uint16_t element_index,
                                     MbValue* out_value,
                                     uint16_t out_size)
{
    uint16_t element_words;
    uint16_t element_bytes;
    uint16_t value_bytes;
    const uint8_t* element_storage;

    if (!mb || !view || !out_value) {
        return -1;
    }

    element_words = mb_reg_scalar_words(view->type);
    element_bytes = (uint16_t)(element_words * 2u);
    if (element_words == 0u || out_size < element_bytes) {
        return -1;
    }

    if (view->getter) {
        mb_fill_native_value_buffer(view->type, mb_value_bytes(out_value), element_words);
        if (view->getter(view->addr,
                         (uint16_t)(element_index * element_words),
                         out_value,
                         element_words,
                         mb->user_ctx) != 0) {
            MB_STATS_INC(mb, callback_errors);
            return -2;
        }
        return mb_native_bytes_to_wire_bytes(view->type, (uint8_t*)(void*)out_value, element_words);
    }

    if (!view->value_ptr) {
        return -1;
    }

    value_bytes = mbDataTypeValueByteCount(view->type, element_words);
    if (value_bytes == 0u || value_bytes > element_bytes) {
        return -1;
    }

    element_storage = (const uint8_t*)view->value_ptr + ((size_t)element_index * value_bytes);
    if (mb_copy_storage_to_native_bytes(view->type,
                                        element_storage,
                                        mb_value_bytes(out_value),
                                        element_words) != 0) {
        return -1;
    }

    return mb_native_bytes_to_wire_bytes(view->type, mb_value_bytes(out_value), element_words);
}
#endif

/**
 * @brief Reads one register view into wire-ready byte buffer.
 * @param mb Pointer to Modbus instance context.
 * @param view Input parameter.
 * @param out_bytes Input parameter.
 * @param out_size Input parameter.
 * @return 0 on success, -1 on read/validation error.
 */
#if MB_HAVE_REG_READ_CATEGORIES
static int mb_read_reg_view_bytes(MbBase* mb,
                                  const MbReadableRegView* view,
                                  MbValue* out_value,
                                  uint16_t out_size)
{
    uint16_t item_len;
    uint16_t total_bytes;

    if (!mb || !view || !out_value) {
        return -1;
    }

    item_len = view->len;
    if (item_len == 0u || item_len > MB_MAX_REGS_PER_REQ) {
        return -1;
    }
    total_bytes = (uint16_t)(item_len * 2u);
    if (out_size < total_bytes) {
        return -1;
    }

    if (view->getter) {
        mb_fill_native_value_buffer(view->type, mb_value_bytes(out_value), item_len);
        if (view->getter(view->addr, 0u, out_value, item_len, mb->user_ctx) != 0) {
            MB_STATS_INC(mb, callback_errors);
            return -2;
        }
    } else {
        if (!view->value_ptr) {
            return -1;
        }
        if (mb_copy_storage_to_native_bytes(view->type,
                                            view->value_ptr,
                                            mb_value_bytes(out_value),
                                            item_len) != 0) {
            return -1;
        }
    }

    return mb_native_bytes_to_wire_bytes(view->type, (uint8_t*)(void*)out_value, item_len);
}
#endif

/**
 * @brief Writes one register item from request bytes via setter or value_ptr storage.
 * @param mb Pointer to Modbus instance context.
 * @param item Input parameter.
 * @param io_bytes Input parameter.
 * @param io_size Input parameter.
 * @return 0 on success, -1 on write/validation error.
 */
#if MB_HAVE_REG_WRITE_CATEGORIES
static int mb_write_reg_item_bytes(MbBase* mb,
                                   const MbHoldingRegItem* item,
                                   const MbRegValidationTableInfo* validations,
                                   uint16_t* cursor,
                                   uint16_t req_start,
                                   MbValue* io_value,
                                   uint16_t io_size,
                                   uint8_t skip_descriptor_validation,
                                   uint8_t* out_exception_code)
{
    MbSetter setter;
    uint16_t item_len;
    uint16_t total_bytes;
    void* write_ptr;

    if (!mb || !item || !io_value || !out_exception_code) {
        return -1;
    }
#if (MB_WRITE_POLICY != MB_WRITE_POLICY_BUFFERED)
    (void)req_start;
#endif
    *out_exception_code = 0u;

    item_len = MB_ITEM_LEN(*item);
    if (item_len == 0u || item_len > MB_MAX_REGS_PER_REQ) {
        return -1;
    }
    total_bytes = (uint16_t)(item_len * 2u);
    if (io_size < total_bytes) {
        return -1;
    }

    setter = MB_ITEM_SETTER(*item);
    if (mb_wire_bytes_to_native_bytes(MB_ITEM_TYPE(*item), mb_value_bytes(io_value), item_len) != 0) {
        return -1;
    }
    if (mbDataTypeActivateValue(MB_ITEM_TYPE(*item), io_value, item_len) != 0) {
        return -1;
    }

#if MB_RUNTIME_REG_VALUE_VALIDATION
    if (!skip_descriptor_validation) {
        int validation_status;
        validation_status = mb_validate_reg_item_all_rules(validations,
                                                           cursor,
                                                           item,
                                                           io_value,
                                                           MB_ITEM_ADDR(*item),
                                                           mb->user_ctx);
        if (validation_status > 0) {
            *out_exception_code = (uint8_t)validation_status;
            return -3;
        }
        if (validation_status != 0) {
            return -1;
        }
    }
#else
    (void)cursor;
    (void)validations;
    (void)skip_descriptor_validation;
#endif

    if (setter) {
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
        if (mb->write_transaction_phase == 2u) {
            return 0;
        }
#endif
        /* Call setter with is_validation_pass=0 for execution phase. */
        int setter_status = setter(MB_ITEM_ADDR(*item), 0u, io_value, item_len, 0, mb->user_ctx);
        if (setter_status != 0) {
            MB_STATS_INC(mb, callback_errors);
            *out_exception_code = mb_map_setter_error_to_exception(setter_status);
            return -2;
        }
        return 0;
    }

    write_ptr = mb_reg_value_ptr_write_ptr(item);
    if (!write_ptr) {
        return -1;
    }
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    if (mb->write_transaction_phase == 1u) {
        return mb_buffered_stage_reg_native(mb,
                                            MB_ITEM_ADDR(*item),
                                            req_start,
                                            mb_value_bytes(io_value),
                                            total_bytes);
    }
#endif

    return mb_write_native_bytes_to_storage(MB_ITEM_TYPE(*item), mb_value_bytes(io_value), item_len, write_ptr);
}
#endif

#if MB_HAVE_REG_WRITE_CATEGORIES
static int mb_write_reg_elements(MbBase* mb,
                                 const MbHoldingRegItem* item,
                                 const MbRegValidationTableInfo* validations,
                                 uint16_t* cursor,
                                 uint16_t item_start,
                                 uint16_t overlap_start,
                                 uint16_t overlap_end,
                                 uint16_t req_start,
                                 uint8_t fc,
                                 uint8_t validation_pass,
                                 uint8_t skip_descriptor_validation,
                                 uint8_t* out_exception_code)
{
    uint16_t element_words;
    uint16_t element_bytes;
    uint16_t value_bytes;
    uint16_t first_element;
    uint16_t last_element;
    MbValue* stage = NULL;

    if (!mb || !item || !out_exception_code) {
        return -1;
    }
    *out_exception_code = 0u;

    element_words = mb_reg_scalar_words(MB_ITEM_TYPE(*item));
    if (element_words == 0u) {
        return -1;
    }
    element_bytes = (uint16_t)(element_words * 2u);
    value_bytes = mbDataTypeValueByteCount(MB_ITEM_TYPE(*item), element_words);
    if (value_bytes == 0u || value_bytes > element_bytes) {
        return -1;
    }
    if (mb_get_reg_stage_value(mb, element_bytes, &stage) != 0) {
        return -1;
    }

    first_element = (uint16_t)((overlap_start - item_start) / element_words);
    last_element = (uint16_t)((overlap_end - item_start) / element_words);

    for (uint16_t element = first_element; element <= last_element; element++) {
        uint16_t element_start = (uint16_t)(item_start + element * element_words);
        uint16_t element_end = (uint16_t)(element_start + element_words - 1u);
        uint16_t write_start = (overlap_start > element_start) ? overlap_start : element_start;
        uint16_t write_end = (overlap_end < element_end) ? overlap_end : element_end;
        uint8_t full_element = (uint8_t)((write_start == element_start && write_end == element_end) ? 1u : 0u);
        MbHoldingRegItem element_item = *item;
        MbSetter setter;

        element_item.addr = element_start;
        element_item.len = MB_REG_PACK_LEN(element_words, MB_ITEM_WRITE_FULL(*item));
#if !defined(MB_USE_PACKED_TABLE)
        element_item.write_full = MB_ITEM_WRITE_FULL(*item);
#endif
        if (MB_ITEM_VALUE_PTR(*item)) {
            element_item.value_ptr = (const uint8_t*)MB_ITEM_VALUE_PTR(*item) + ((size_t)element * value_bytes);
        }

        memset(mb_value_bytes(stage), 0, element_bytes);
        if (!full_element) {
            MbReadableRegView view;
            int read_status;

            view.addr = MB_ITEM_ADDR(*item);
            view.len = MB_ITEM_LEN(*item);
            view.type = MB_ITEM_TYPE(*item);
            view.value_ptr = MB_ITEM_VALUE_PTR(*item);
            view.getter = MB_ITEM_GETTER(*item);

            read_status = mb_reg_element_wire_bytes(mb, &view, element, stage, element_bytes);
            if (read_status != 0) {
                return read_status;
            }
        }

        for (uint32_t word = write_start; word <= write_end; word++) {
            int ok = 0;
            uint16_t req_word = mb_get_req_reg_word(mb, fc, (uint16_t)(word - req_start), &ok);
            uint16_t word_in_element = (uint16_t)(word - element_start);

            if (!ok) {
                return -3;
            }
            mb_value_bytes(stage)[(uint16_t)(word_in_element * 2u)] = (uint8_t)((req_word >> 8) & 0xFFu);
            mb_value_bytes(stage)[(uint16_t)(word_in_element * 2u + 1u)] = (uint8_t)(req_word & 0xFFu);
        }

        if (mb_wire_bytes_to_native_bytes(MB_ITEM_TYPE(element_item), mb_value_bytes(stage), element_words) != 0) {
            return -1;
        }
        if (mbDataTypeActivateValue(MB_ITEM_TYPE(element_item), stage, element_words) != 0) {
            return -1;
        }

#if MB_RUNTIME_REG_VALUE_VALIDATION
        if (!skip_descriptor_validation) {
            int validation_status;
            validation_status = mb_validate_reg_item_all_rules(validations,
                                                               cursor,
                                                               &element_item,
                                                               stage,
                                                               item_start,
                                                               mb->user_ctx);
            if (validation_status > 0) {
                *out_exception_code = (uint8_t)validation_status;
                return -3;
            }
            if (validation_status != 0) {
                return -1;
            }
        }
#else
        (void)cursor;
        (void)validations;
        (void)skip_descriptor_validation;
#endif

        setter = MB_ITEM_SETTER(element_item);
        if (setter) {
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
            if (mb->write_transaction_phase == 2u) {
                continue;
            }
#endif
            int setter_status = setter(MB_ITEM_ADDR(*item),
                                       (uint16_t)(element_start - item_start),
                                       stage,
                                       element_words,
                                       validation_pass ? 1u : 0u,
                                       mb->user_ctx);
            if (setter_status != 0) {
                MB_STATS_INC(mb, callback_errors);
                *out_exception_code = mb_map_setter_error_to_exception(setter_status);
                return -2;
            }
        } else if (!validation_pass) {
            void* write_ptr = mb_reg_value_ptr_write_ptr(&element_item);

            if (!write_ptr) {
                return -1;
            }
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
            if (mb->write_transaction_phase == 1u) {
                if (mb_buffered_stage_reg_native(mb,
                                                 element_start,
                                                 req_start,
                                                 mb_value_bytes(stage),
                                                 element_bytes) != 0) {
                    return -1;
                }
                continue;
            }
#endif
            if (mb_write_native_bytes_to_storage(MB_ITEM_TYPE(element_item),
                                                 mb_value_bytes(stage),
                                                 element_words,
                                                 write_ptr) != 0) {
                return -1;
            }
        }
    }

    return 0;
}
#endif

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED) && MB_HAVE_REG_WRITE_CATEGORIES
static int mb_buffered_commit_reg_range(MbBase* mb,
                                        const MbTableInfo* tbl,
                                        const MbRegAccessTableInfo* access,
                                        uint16_t first_relevant_idx,
                                        uint16_t req_start,
                                        uint16_t count)
{
    uint16_t req_end = (uint16_t)(req_start + count - 1u);
    uint32_t curr = req_start;
    uint16_t idx;

#if !defined(MB_FEATURE_ACCESS_CONTROL)
    (void)access;
#endif

    for (idx = first_relevant_idx; idx < tbl->count && curr <= req_end; idx++) {
        MbHoldingRegItem item;
        uint16_t item_start;
        uint16_t item_len;
        uint16_t item_end;
        uint16_t overlap_start;
        uint16_t overlap_end;
        uint16_t overlap_len;

        MB_TABLE_READ(item, (const MbHoldingRegItem*)tbl->items, idx);
        item_start = MB_ITEM_ADDR(item);
        item_len = MB_ITEM_LEN(item);
        item_end = (uint16_t)(item_start + item_len - 1u);
        if (item_start > req_end) {
            break;
        }
        if (curr < item_start) {
#if defined(MB_FEATURE_HOLES) && defined(MB_HOLES_WRITE_IGNORE)
            curr = item_start;
#else
            return -1;
#endif
        }
        if (curr > item_end) {
            continue;
        }

        overlap_start = curr > item_start ? curr : item_start;
        overlap_end = item_end < req_end ? item_end : req_end;
        overlap_len = (uint16_t)(overlap_end - overlap_start + 1u);

#if defined(MB_FEATURE_ACCESS_CONTROL)
        if (mb->write_access_level <
            mb_find_reg_access_range(access, overlap_start, overlap_len, 1u)) {
#if defined(MB_ACCESS_DENY_WRITE_IGNORE)
            curr = (uint32_t)overlap_end + 1u;
            continue;
#else
            return -1;
#endif
        }
#endif
#if defined(MB_FEATURE_FULL_ACCESS_POLICY)
        if (MB_ITEM_WRITE_FULL(item) &&
            mb_reg_write_full_violation(MB_ITEM_TYPE(item),
                                        item_start,
                                        item_end,
                                        overlap_start,
                                        overlap_end)) {
#if defined(MB_FULL_WRITE_SKIP_PARTIAL)
            curr = (uint32_t)overlap_end + 1u;
            continue;
#else
            return -1;
#endif
        }
#endif

        if (!MB_ITEM_SETTER(item)) {
            uint16_t scalar_words = mb_reg_scalar_words(MB_ITEM_TYPE(item));

            if (scalar_words != 0u && mb_reg_is_scalar_sequence(MB_ITEM_TYPE(item), item_len)) {
                uint16_t value_bytes = mbDataTypeValueByteCount(MB_ITEM_TYPE(item), scalar_words);
                uint16_t first_element = (uint16_t)((overlap_start - item_start) / scalar_words);
                uint16_t last_element = (uint16_t)((overlap_end - item_start) / scalar_words);
                uint16_t element;

                for (element = first_element; element <= last_element; element++) {
                    uint16_t element_start = (uint16_t)(item_start + element * scalar_words);
                    uint16_t element_bytes = (uint16_t)(scalar_words * 2u);
                    const uint8_t* native = mb_buffered_reg_native_slot(mb,
                                                                         element_start,
                                                                         req_start,
                                                                         element_bytes);
                    uint8_t* write_ptr;
                    if (!native || value_bytes == 0u) {
                        return -1;
                    }
                    write_ptr = (uint8_t*)mb_reg_value_ptr_write_ptr(&item);
                    if (!write_ptr ||
                        mb_write_native_bytes_to_storage(MB_ITEM_TYPE(item),
                                                         native,
                                                         scalar_words,
                                                         write_ptr + (size_t)element * value_bytes) != 0) {
                        return -1;
                    }
                }
            } else {
                uint16_t item_bytes = (uint16_t)(item_len * 2u);
                const uint8_t* native = mb_buffered_reg_native_slot(mb,
                                                                     item_start,
                                                                     req_start,
                                                                     item_bytes);
                void* write_ptr = mb_reg_value_ptr_write_ptr(&item);
                if (!native || !write_ptr ||
                    mb_write_native_bytes_to_storage(MB_ITEM_TYPE(item),
                                                     native,
                                                     item_len,
                                                     write_ptr) != 0) {
                    return -1;
                }
            }
        }

        curr = (uint32_t)overlap_end + 1u;
    }

    return curr > req_end ? 0 : -1;
}
#endif

/**
 * @brief Reads one requested register word from FC6/FC16 payload.
 * @param mb Pointer to Modbus instance context.
 * @param fc Modbus function code.
 * @param index Zero-based element index.
 * @param ok Input parameter.
 * @return Requested register word value; sets ok flag on success.
 */
#if MB_HAVE_REG_WRITE_CATEGORIES
uint16_t mb_get_req_reg_word(MbBase* mb, uint8_t fc, uint16_t index, int* ok)
{
    /* Extract a register word from request payload with bounds validation. */
    uint16_t data_byte_abs;
    if (ok) {
        *ok = 0;
    }
    if (!mb) {
        return 0;
    }
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    if (mb->write_transaction_phase != 0u) {
        uint16_t byte_index;
        uint16_t payload_end;
        if (index > (uint16_t)(UINT16_MAX / 2u) ||
            !mb_u16_add_with_limit((uint16_t)MB_WRITE_TRANSACTION_REGISTER_PAYLOAD_OFFSET,
                                   (uint16_t)(index * 2u),
                                   UINT16_MAX,
                                   &byte_index) ||
            !mb_u16_add_with_limit((uint16_t)MB_WRITE_TRANSACTION_REGISTER_PAYLOAD_OFFSET,
                                   mb->write_transaction_window_length,
                                   (uint16_t)sizeof(mb->write_transaction_window),
                                   &payload_end) ||
            byte_index >= payload_end ||
            (uint16_t)(payload_end - byte_index) < 2u) {
            return 0u;
        }
        if (ok) {
            *ok = 1;
        }
        return (uint16_t)(((uint16_t)mb->write_transaction_window[byte_index] << 8) |
                          mb->write_transaction_window[byte_index + 1u]);
    }
#endif
    if (fc == MB_FC_WRITE_SINGLE_REGISTER) {
        if (index != 0) {
            return 0;
        }
        data_byte_abs = (uint16_t)(mb->request_pdu_offset + 2);
    } else {
        data_byte_abs = (uint16_t)(mb->request_pdu_offset + 5 + (index * 2));
    }
    {
        uint16_t value = mb_req_read_u16(mb, data_byte_abs, ok);
        if (ok && *ok) {
            return value;
        }
        return 0u;
    }
}
#endif

/**
 * @brief Copies register words from request payload into a contiguous byte buffer.
 * @param mb Pointer to Modbus instance context.
 * @param fc Modbus function code.
 * @param start_index Input parameter.
 * @param word_count Input parameter.
 * @param out_bytes Input parameter.
 * @return 0 on success, -1 on bounds/validation failure.
 */
#if MB_HAVE_REG_WRITE_CATEGORIES
static int mb_copy_req_reg_words_to_bytes(MbBase* mb,
                                          uint8_t fc,
                                          uint16_t start_index,
                                          uint16_t word_count,
                                          uint8_t* out_bytes)
{
    uint16_t i;

    if (!mb || !out_bytes) {
        return -1;
    }

    for (i = 0u; i < word_count; i++) {
        int ok = 0;
        uint16_t value = mb_get_req_reg_word(mb, fc, (uint16_t)(start_index + i), &ok);
        if (!ok) {
            return -1;
        }
        out_bytes[(uint16_t)(i * 2u)] = (uint8_t)((value >> 8) & 0xFFu);
        out_bytes[(uint16_t)(i * 2u + 1u)] = (uint8_t)(value & 0xFFu);
    }

    return 0;
}
#endif

#if MB_HAVE_REG_WRITE_CATEGORIES
static int mb_prepare_reg_item_write_wire_bytes(MbBase* mb,
                                                const MbHoldingRegItem* item,
                                                uint16_t item_start,
                                                uint16_t overlap_start,
                                                uint16_t overlap_end,
                                                uint16_t req_start,
                                                uint8_t fc,
                                                MbValue* out_value,
                                                uint16_t out_size)
{
    uint16_t item_len;
    uint16_t item_end;
    uint16_t item_bytes;

    if (!mb || !item || !out_value) {
        return -1;
    }

    item_len = MB_ITEM_LEN(*item);
    if (item_len == 0u || item_len > MB_MAX_REGS_PER_REQ) {
        return -1;
    }
    item_end = (uint16_t)(item_start + item_len - 1u);
    item_bytes = (uint16_t)(item_len * 2u);
    if (out_size < item_bytes ||
        overlap_start < item_start ||
        overlap_end > item_end ||
        overlap_start > overlap_end) {
        return -1;
    }

    if (overlap_start == item_start && overlap_end == item_end) {
        if (item_start < req_start) {
            return -1;
        }
        return mb_copy_req_reg_words_to_bytes(mb,
                                              fc,
                                              (uint16_t)(item_start - req_start),
                                              item_len,
                                              mb_value_bytes(out_value));
    }

    {
        MbReadableRegView view;
        int read_status;

        mb_make_holding_reg_read_view(item, &view);
        read_status = mb_read_reg_view_bytes(mb, &view, out_value, out_size);
        if (read_status != 0) {
            return read_status;
        }
    }

    for (uint32_t word = overlap_start; word <= overlap_end; word++) {
        int ok = 0;
        uint16_t req_word = mb_get_req_reg_word(mb, fc, (uint16_t)(word - req_start), &ok);
        uint16_t word_in_item = (uint16_t)(word - item_start);

        if (!ok) {
            return -3;
        }
        mb_value_bytes(out_value)[(uint16_t)(word_in_item * 2u)] = (uint8_t)((req_word >> 8) & 0xFFu);
        mb_value_bytes(out_value)[(uint16_t)(word_in_item * 2u + 1u)] = (uint8_t)(req_word & 0xFFu);
    }

    return 0;
}
#endif

#if MB_HAVE_REG_READ_CATEGORIES
/**
 * @brief Executes register-table read over requested range with holes/access/partial policies.
 * @param mb Pointer to Modbus instance context.
 * @param tbl Pointer to table metadata/descriptor.
 * @param fc Modbus function code.
 * @param start_addr Input parameter.
 * @param count Number of coils/registers to process.
 * @return Modbus status code (MB_STATUS_OK on success).
 */
uint8_t mb_table_read_regs(MbBase* mb, const MbTableInfo* tbl,
                                  const MbRegAccessTableInfo* access,
                                  uint8_t fc,
                                  uint16_t start_addr,
                                  uint16_t count,
                                  uint8_t is_input_table)
{
    /* Range check -> access control -> getter/direct read -> response pack. */
    uint16_t req_start = start_addr;
    uint16_t req_end = (uint16_t)(start_addr + count - 1u);
    uint32_t curr = req_start;
    uint16_t idx;

#if !defined(MB_FEATURE_ACCESS_CONTROL) || defined(MB_DISABLE_READ_ACCESS_SPECIFIER)
    (void)access;
#endif
    (void)fc;

    if (mb_outer_range_violation(tbl, start_addr, count)) {
        mb_log_evt(mb, fc, start_addr, count, MB_EVT_OUTER_RANGE_READ, MB_LOG_LVL_ERROR);
        return MB_STATUS_ILLEGAL_DATA_ADDRESS;
    }

    for (idx = mb_find_first_descriptor(tbl,
                                        req_start,
                                        is_input_table
                                            ? (uint16_t)sizeof(MbInputRegItem)
                                            : (uint16_t)sizeof(MbHoldingRegItem));
         idx < tbl->count && curr <= req_end;
         idx++) {
        MbReadableRegView item;

        if (is_input_table) {
            MbInputRegItem raw_item;
            MB_TABLE_READ(raw_item, (const MbInputRegItem*)tbl->items, idx);
            mb_make_input_reg_read_view(&raw_item, &item);
        } else {
            MbHoldingRegItem raw_item;
            MB_TABLE_READ(raw_item, (const MbHoldingRegItem*)tbl->items, idx);
            mb_make_holding_reg_read_view(&raw_item, &item);
        }

        uint16_t item_start = item.addr;
        uint16_t item_len = item.len;
        uint16_t item_end = (uint16_t)(item_start + item_len - 1u);

        if (item_start > req_end) {
            break;
        }

        if (curr < item_start) {
            uint16_t gap_start = curr;
            uint16_t gap_end = (uint16_t)((item_start - 1u < req_end) ? (item_start - 1u) : req_end);
            uint16_t gap_len = (uint16_t)(gap_end - gap_start + 1u);
            (void)gap_len;
#if defined(MB_FEATURE_HOLES)
            mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_READ, MB_LOG_LVL_WARN);
            for (uint16_t i = 0; i < gap_len; i++) {
                uint16_t resp_index = (uint16_t)(gap_start - req_start + i);
                mbWriteRegisterToResponse(mb, resp_index, (uint16_t)MB_HOLES_READ_FILL_WORD);
            }
            curr = (uint32_t)gap_end + 1u;
            if (curr > req_end) {
                break;
            }
#else
            mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_READ, MB_LOG_LVL_WARN);
            return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
        }

        if (curr > item_end) {
            continue;
        }

        uint16_t overlap_start = (curr > item_start) ? curr : item_start;
        uint16_t overlap_end = (item_end < req_end) ? item_end : req_end;
        uint16_t overlap_len = (uint16_t)(overlap_end - overlap_start + 1u);
#if defined(MB_FEATURE_ACCESS_CONTROL) && !defined(MB_DISABLE_READ_ACCESS_SPECIFIER)
        if (mb->read_access_level < mb_find_reg_access_range(access, overlap_start, overlap_len, 0u)) {
#if defined(MB_ACCESS_DENY_READ_CONST_WORD)
            mb_log_evt(mb, fc, overlap_start, overlap_len, MB_EVT_ACCESS_DENIED_READ, MB_LOG_LVL_WARN);
            for (uint16_t i = 0; i < overlap_len; i++) {
                uint16_t resp_index = (uint16_t)(overlap_start - req_start + i);
                mbWriteRegisterToResponse(mb, resp_index, (uint16_t)MB_ACCESS_DENY_READ_CONST_WORD);
            }
            curr = (uint32_t)overlap_end + 1u;
            continue;
#else
            mb_log_evt(mb, fc, overlap_start, overlap_len, MB_EVT_ACCESS_DENIED_READ, MB_LOG_LVL_WARN);
            return MB_ACCESS_DENY_READ_EXC_CODE;
#endif
        }
#endif
        if (mb_reg_is_scalar_sequence(item.type, item_len)) {
            uint16_t element_words = mb_reg_scalar_words(item.type);
            uint16_t stage_bytes = (uint16_t)(element_words * 2u);
            MbValue* stage = NULL;
            uint16_t cached_element = 0xFFFFu;

            if (mb_get_reg_stage_value(mb, stage_bytes, &stage) != 0) {
                return MB_STATUS_SLAVE_DEVICE_FAILURE;
            }

            for (uint16_t i = 0; i < overlap_len; i++) {
                uint16_t word_index = (uint16_t)(overlap_start - item_start + i);
                uint16_t element_index = (uint16_t)(word_index / element_words);
                uint16_t word_in_element = (uint16_t)(word_index % element_words);
                uint16_t resp_index = (uint16_t)(overlap_start - req_start + i);
                uint16_t byte_index = (uint16_t)(word_in_element * 2u);
                uint16_t value;

                if (element_index != cached_element) {
                    int read_status = mb_reg_element_wire_bytes(mb,
                                                                &item,
                                                                element_index,
                                                                stage,
                                                                stage_bytes);
                    if (read_status == -2) {
                        mb_log_callback_event(mb, MB_EVT_CALLBACK_GETTER_ERROR, fc, overlap_start, overlap_len);
                        return MB_GETTER_ERROR_EXC_CODE;
                    }
                    if (read_status != 0) {
                        return MB_STATUS_SLAVE_DEVICE_FAILURE;
                    }
                    cached_element = element_index;
                }

                value = (uint16_t)(((uint16_t)mb_value_bytes(stage)[byte_index] << 8) |
                                   (uint16_t)mb_value_bytes(stage)[byte_index + 1u]);
                mbWriteRegisterToResponse(mb, resp_index, value);
            }
        } else {
            MbValue* stage = NULL;
            uint16_t stage_bytes = (uint16_t)(item_len * 2u);
            int read_status;

            if (mb_get_reg_stage_value(mb, stage_bytes, &stage) != 0) {
                return MB_STATUS_SLAVE_DEVICE_FAILURE;
            }
            read_status = mb_read_reg_view_bytes(mb, &item, stage, stage_bytes);
            if (read_status == -2) {
                mb_log_callback_event(mb, MB_EVT_CALLBACK_GETTER_ERROR, fc, overlap_start, overlap_len);
                return MB_GETTER_ERROR_EXC_CODE;
            }
            if (read_status != 0) {
                return MB_STATUS_SLAVE_DEVICE_FAILURE;
            }

            for (uint16_t i = 0; i < overlap_len; i++) {
                uint16_t word_index = (uint16_t)(overlap_start - item_start + i);
                uint16_t resp_index = (uint16_t)(overlap_start - req_start + i);
                uint16_t byte_index = (uint16_t)(word_index * 2u);
                uint16_t value = (uint16_t)(((uint16_t)mb_value_bytes(stage)[byte_index] << 8) |
                                            (uint16_t)mb_value_bytes(stage)[byte_index + 1u]);
                mbWriteRegisterToResponse(mb, resp_index, value);
            }
        }

        curr = (uint32_t)overlap_end + 1u;
    }

    if (curr <= req_end) {
        uint16_t gap_start = curr;
        uint16_t gap_end = req_end;
        uint16_t gap_len = (uint16_t)(gap_end - gap_start + 1u);
        (void)gap_len;
#if defined(MB_FEATURE_HOLES)
        mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_READ, MB_LOG_LVL_WARN);
        for (uint16_t i = 0; i < gap_len; i++) {
            uint16_t resp_index = (uint16_t)(gap_start - req_start + i);
            mbWriteRegisterToResponse(mb, resp_index, (uint16_t)MB_HOLES_READ_FILL_WORD);
        }
#else
        mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_READ, MB_LOG_LVL_WARN);
        return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
    }

    return MB_STATUS_OK;
}

#endif


#if MB_HAVE_REG_WRITE_CATEGORIES
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
#define MB_REG_WRITE_PASS_ATTR MB_INTERNAL_NOINLINE
#else
#define MB_REG_WRITE_PASS_ATTR MB_INTERNAL_FORCEINLINE
#endif

/**
 * @brief Validates a register-table write without applying it.
 *
 * This pass checks address/access/policy constraints for every write policy.
 * With MB_WRITE_POLICY_PREVALIDATE it also calls setters in validation mode.
 *
 * SETTER VALIDATION (with MB_WRITE_POLICY_PREVALIDATE):
 *   - Pre-validation pass: Setter called with is_validation_pass=1 (validate without side effects)
 *   - Execution pass: Setter called with is_validation_pass=0 (apply value)
 *   - Errors: Setter errors are DEFERRED (not returned immediately)
 *
 * ERROR PRIORITY (with deferred handling):
 *   1. Address/range violations -> return immediately (highest)
 *   2. Access control denials -> return immediately
 *   3. Full-write policy violations -> return immediately
 *   4. Setter validation errors -> defer, return after phase 1 (lowest priority)
 *
 * This ensures structural errors (address/access) are always reported before value errors.
 *
 * @param mb Pointer to Modbus instance context.
 * @param tbl Pointer to table metadata/descriptor.
 * @param fc Modbus function code.
 * @param start_addr Input parameter.
 * @param count Number of registers to process.
 * @return Modbus status code (MB_STATUS_OK on success).
 */
static MB_REG_WRITE_PASS_ATTR uint8_t mb_validate_reg_write_range(
    MbBase* mb,
    const MbTableInfo* tbl,
    const MbRegValidationTableInfo* validations,
    const MbRegAccessTableInfo* access,
    uint8_t fc,
    uint16_t start_addr,
    uint16_t count)
{
#if MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE
    uint16_t validation_cursor = UINT16_MAX;
#endif
    uint16_t req_start = start_addr;
    uint16_t req_end = (uint16_t)(start_addr + count - 1u);
    uint32_t curr;
    uint16_t idx;
    uint16_t first_relevant_idx;

    /* Deferred setter validation error: collect all address/access/policy errors first,
     * return setter error only after confirming all requests are fundamentally valid.
     * This ensures address problems are always reported before value problems.
     */
    uint8_t have_setter_fail = 0u;
    uint8_t setter_fail_code = (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE;

#if !defined(MB_FEATURE_ACCESS_CONTROL)
    (void)access;
#endif
#if (MB_WRITE_POLICY != MB_WRITE_POLICY_PREVALIDATE)
    (void)validations;
#endif

    /* Reject invalid write widths before touching table state. FC16 has the
     * stricter Modbus limit, while FC6 reaches this path as a one-word write.
     */
    {
        uint16_t max_count = (fc == MB_FC_WRITE_MULTIPLE_REGISTERS)
            ? (uint16_t)MB_MAX_WRITE_REGS_PER_REQ
            : (uint16_t)MB_MAX_REGS_PER_REQ;
        if (count == 0u || count > max_count) {
            return MB_STATUS_ILLEGAL_DATA_VALUE;
        }
    }

    /* The request must fit the derived outer table span before per-item
     * traversal can make sense.
     */
    if (mb_outer_range_violation(tbl, start_addr, count)) {
        mb_log_evt(mb, fc, start_addr, count, MB_EVT_OUTER_RANGE_WRITE, MB_LOG_LVL_ERROR);
        return MB_STATUS_ILLEGAL_DATA_ADDRESS;
    }

    /* Validate that every requested Modbus word can be read from the parsed
     * request payload before running descriptor validation or setters.
     */
    for (idx = 0u; idx < count; idx++) {
        int ok = 0;
        (void)mb_get_req_reg_word(mb, fc, idx, &ok);
        if (!ok) {
            return MB_STATUS_ILLEGAL_DATA_VALUE;
        }
    }

    /* Walk the holding table once for the affected address range. The loop
     * handles holes, access rules, write_full policy, descriptor validation,
     * and two-phase setter/direct-storage writes.
     */
    first_relevant_idx = mb_find_first_descriptor(tbl,
                                                  req_start,
                                                  (uint16_t)sizeof(MbHoldingRegItem));
    curr = req_start;
    for (idx = first_relevant_idx; idx < tbl->count && curr <= req_end; idx++) {
        MbHoldingRegItem item;
        uint16_t item_start;
        uint16_t item_len;
        uint16_t item_end;

        MB_TABLE_READ(item, (const MbHoldingRegItem*)tbl->items, idx);
        item_start = MB_ITEM_ADDR(item);
        item_len = MB_ITEM_LEN(item);
        item_end = (uint16_t)(item_start + item_len - 1u);

        if (item_start > req_end) {
            break;
        }
        if (curr < item_start) {
            uint16_t gap_start = curr;
            uint16_t gap_end = (uint16_t)((item_start - 1u < req_end) ? (item_start - 1u) : req_end);
            uint16_t gap_len = (uint16_t)(gap_end - gap_start + 1u);
            (void)gap_len;
#if defined(MB_FEATURE_HOLES)
            mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_WRITE, MB_LOG_LVL_WARN);
#if defined(MB_HOLES_WRITE_IGNORE)
            curr = (uint32_t)gap_end + 1u;
#else
            return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
#else
            mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_WRITE, MB_LOG_LVL_WARN);
            return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
        }

        if (curr > item_end) {
            continue;
        }

        {
            uint16_t overlap_start = (curr > item_start) ? curr : item_start;
            uint16_t overlap_end = (item_end < req_end) ? item_end : req_end;
            uint16_t overlap_len = (uint16_t)(overlap_end - overlap_start + 1u);
            uint8_t is_partial = (uint8_t)((item_len > 1u &&
                                            (overlap_start > item_start || overlap_end < item_end)) ? 1u : 0u);
            (void)overlap_len;
            (void)is_partial;

#if defined(MB_FEATURE_ACCESS_CONTROL)
            if (mb->write_access_level < mb_find_reg_access_range(access, overlap_start, overlap_len, 1u)) {
#if defined(MB_ACCESS_DENY_WRITE_IGNORE)
                mb_log_evt(mb, fc, overlap_start, overlap_len, MB_EVT_ACCESS_DENIED_WRITE, MB_LOG_LVL_WARN);
                curr = (uint32_t)overlap_end + 1u;
                continue;
#else
                mb_log_evt(mb, fc, overlap_start, overlap_len, MB_EVT_ACCESS_DENIED_WRITE, MB_LOG_LVL_WARN);
                return MB_ACCESS_DENY_WRITE_EXC_CODE;
#endif
            }
#endif
#if defined(MB_FEATURE_FULL_ACCESS_POLICY)
            if (MB_ITEM_WRITE_FULL(item) &&
                mb_reg_write_full_violation(MB_ITEM_TYPE(item),
                                            item_start,
                                            item_end,
                                            overlap_start,
                                            overlap_end)) {
#if defined(MB_FULL_WRITE_SKIP_PARTIAL)
                mb_log_evt(mb, fc, overlap_start, overlap_len, MB_EVT_PARTIAL_WRITE_SKIP, MB_LOG_LVL_WARN);
                curr = (uint32_t)overlap_end + 1u;
                continue;
#else
                mb_log_evt(mb, fc, overlap_start, overlap_len, MB_EVT_PARTIAL_WRITE_EXC, MB_LOG_LVL_WARN);
                return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
            }
#endif



            /* PREVALIDATE policy: validate setter before any writes are committed.
             * Collect setter validation failures instead of returning immediately,
             * to ensure address/access/policy errors take priority over value errors.
             */
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
            if (MB_ITEM_SETTER(item) ||
                mb_has_reg_validation_range(validations, &validation_cursor, &item, overlap_start, overlap_len)) {
                if (mb_reg_is_scalar_sequence(MB_ITEM_TYPE(item), item_len)) {
                    uint8_t write_exception_code = 0u;
                    int element_status = mb_write_reg_elements(mb,
                                                               &item,
                                                               validations,
                                                               &validation_cursor,
                                                               item_start,
                                                               overlap_start,
                                                               overlap_end,
                                                               req_start,
                                                               fc,
                                                               1u,
                                                               0u,
                                                               &write_exception_code);
                    if (element_status == -2) {
                        mb_log_callback_event(mb, MB_EVT_CALLBACK_SETTER_ERROR, fc, overlap_start, overlap_len);
                        have_setter_fail = 1u;
                        if (setter_fail_code == (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE && write_exception_code != 0u) {
                            setter_fail_code = write_exception_code;
                        }
                        curr = (uint32_t)overlap_end + 1u;
                        continue;
                    }
                    if (element_status == -3) {
                        have_setter_fail = 1u;
                        if (setter_fail_code == (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE && write_exception_code != 0u) {
                            setter_fail_code = write_exception_code;
                        }
                        curr = (uint32_t)overlap_end + 1u;
                        continue;
                    }
                    if (element_status != 0) {
                        return MB_STATUS_SLAVE_DEVICE_FAILURE;
                    }

                    curr = (uint32_t)overlap_end + 1u;
                    continue;
                }

                MbValue* stage = NULL;
                uint16_t stage_bytes = (uint16_t)(item_len * 2u);
                int validation_status;

                if (mb_get_reg_stage_value(mb, stage_bytes, &stage) != 0) {
                    return MB_STATUS_SLAVE_DEVICE_FAILURE;
                }
                validation_status = mb_prepare_reg_item_write_wire_bytes(mb,
                                                                          &item,
                                                                          item_start,
                                                                          overlap_start,
                                                                          overlap_end,
                                                                          req_start,
                                                                          fc,
                                                                          stage,
                                                                          stage_bytes);
                if (validation_status == -2) {
                    mb_log_callback_event(mb, MB_EVT_CALLBACK_GETTER_ERROR, fc, overlap_start, overlap_len);
                    return MB_GETTER_ERROR_EXC_CODE;
                }
                if (validation_status == -3) {
                    return MB_STATUS_ILLEGAL_DATA_VALUE;
                }
                if (validation_status != 0) {
                    return MB_STATUS_SLAVE_DEVICE_FAILURE;
                }
                if (mb_wire_bytes_to_native_bytes(MB_ITEM_TYPE(item), mb_value_bytes(stage), item_len) != 0) {
                    return MB_STATUS_SLAVE_DEVICE_FAILURE;
                }
                if (mbDataTypeActivateValue(MB_ITEM_TYPE(item), stage, item_len) != 0) {
                    return MB_STATUS_SLAVE_DEVICE_FAILURE;
                }

#if MB_RUNTIME_REG_VALUE_VALIDATION
                validation_status = mb_validate_reg_item_all_rules(validations,
                                                                   &validation_cursor,
                                                                   &item,
                                                                   stage,
                                                                   item_start,
                                                                   mb->user_ctx);
                if (validation_status > 0) {
                    have_setter_fail = 1u;
                    if (setter_fail_code == (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE) {
                        setter_fail_code = (uint8_t)validation_status;
                    }
                    curr = (uint32_t)overlap_end + 1u;
                    continue;
                }
                if (validation_status != 0) {
                    return MB_STATUS_SLAVE_DEVICE_FAILURE;
                }
#else
                (void)validations;
#endif

                /* Call setter with is_validation_pass=1 to validate value only,
                 * without side effects. Collect validation failures instead of
                 * short-circuiting; this ensures all address/access/policy errors
                 * are discovered and reported before setter errors.
                 */
                if (MB_ITEM_SETTER(item)) {
                    int setter_status = MB_ITEM_SETTER(item)(MB_ITEM_ADDR(item), 0u, stage, item_len, 1, mb->user_ctx);
                    if (setter_status != 0) {
                        MB_STATS_INC(mb, callback_errors);
                        mb_log_callback_event(mb, MB_EVT_CALLBACK_SETTER_ERROR, fc, item_start, item_len);
                        /* Defer error: continue validation loop to catch any address/access
                         * errors in remaining items. Setter error returned after loop.
                         */
                        have_setter_fail = 1u;
                        if (setter_fail_code == (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE) {
                            setter_fail_code = mb_map_setter_error_to_exception(setter_status);
                        }
                    }
                }
            }
#endif

            curr = (uint32_t)overlap_end + 1u;
        }
    }

    if (curr <= req_end) {
        uint16_t gap_start = curr;
        uint16_t gap_end = req_end;
        uint16_t gap_len = (uint16_t)(gap_end - gap_start + 1u);
        (void)gap_len;
#if defined(MB_FEATURE_HOLES)
        mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_WRITE, MB_LOG_LVL_WARN);
#if defined(MB_HOLES_WRITE_IGNORE)
#else
        return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
#else
        mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_WRITE, MB_LOG_LVL_WARN);
        return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
    }

    /* Return any deferred setter validation error (only if no address/access errors found).
     * Error priority: address > access > policy > setter value
     */
    if (have_setter_fail) {
        return setter_fail_code;
    }

    return MB_STATUS_OK;
}

/* PREVALIDATE keeps execution in a separate non-inlined frame so LTO cannot
 * retain both pass descriptors and their callback arguments in one large AVR
 * stack frame.  Single-pass policies force this helper inline: there the
 * extra call frame would only increase stack use. */
static MB_REG_WRITE_PASS_ATTR uint8_t mb_apply_reg_write_range(
    MbBase* mb,
    const MbTableInfo* tbl,
    const MbRegValidationTableInfo* validations,
    const MbRegAccessTableInfo* access,
    uint8_t fc,
    uint16_t start_addr,
    uint16_t count)
{
    uint16_t validation_cursor = UINT16_MAX;
    uint16_t req_start = start_addr;
    uint16_t req_end = (uint16_t)(start_addr + count - 1u);
    uint32_t curr;
    uint16_t idx;
    uint16_t first_relevant_idx;

#if !defined(MB_FEATURE_ACCESS_CONTROL)
    (void)access;
#endif

    first_relevant_idx = mb_find_first_descriptor(tbl,
                                                  req_start,
                                                  (uint16_t)sizeof(MbHoldingRegItem));
    curr = req_start;
    for (idx = first_relevant_idx;
         idx < tbl->count && curr <= req_end;
         idx++) {
        MbHoldingRegItem item;
        uint16_t item_start;
        uint16_t item_len;
        uint16_t item_end;

        MB_TABLE_READ(item, (const MbHoldingRegItem*)tbl->items, idx);
        item_start = MB_ITEM_ADDR(item);
        item_len = MB_ITEM_LEN(item);
        item_end = (uint16_t)(item_start + item_len - 1u);

        if (item_start > req_end) {
            break;
        }
        if (curr < item_start) {
#if defined(MB_FEATURE_HOLES) && defined(MB_HOLES_WRITE_IGNORE)
            uint16_t gap_end = (uint16_t)((item_start - 1u < req_end) ? (item_start - 1u) : req_end);
            curr = (uint32_t)gap_end + 1u;
#else
            return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
        }

        if (curr > item_end) {
            continue;
        }

        {
            uint16_t overlap_start = (curr > item_start) ? curr : item_start;
            uint16_t overlap_end = (item_end < req_end) ? item_end : req_end;
            uint16_t overlap_len = (uint16_t)(overlap_end - overlap_start + 1u);
            uint8_t is_partial = (uint8_t)((item_len > 1u &&
                                            (overlap_start > item_start || overlap_end < item_end)) ? 1u : 0u);
            (void)overlap_len;
            (void)is_partial;

#if defined(MB_FEATURE_ACCESS_CONTROL)
            if (mb->write_access_level < mb_find_reg_access_range(access, overlap_start, overlap_len, 1u)) {
#if defined(MB_ACCESS_DENY_WRITE_IGNORE)
                curr = (uint32_t)overlap_end + 1u;
                continue;
#else
                return MB_ACCESS_DENY_WRITE_EXC_CODE;
#endif
            }
#endif
#if defined(MB_FEATURE_FULL_ACCESS_POLICY)
            if (MB_ITEM_WRITE_FULL(item) &&
                mb_reg_write_full_violation(MB_ITEM_TYPE(item),
                                            item_start,
                                            item_end,
                                            overlap_start,
                                            overlap_end)) {
#if defined(MB_FULL_WRITE_SKIP_PARTIAL)
                curr = (uint32_t)overlap_end + 1u;
                continue;
#else
                return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
            }
#endif

            {
                MbValue* stage = NULL;
                uint16_t stage_bytes = (uint16_t)(item_len * 2u);
                int write_status;
                uint8_t write_exception_code = 0u;

                if (mb_reg_is_scalar_sequence(MB_ITEM_TYPE(item), item_len)) {
                    mb_accumulate_post_write_reg_range(mb, overlap_start, overlap_len);
                    write_status = mb_write_reg_elements(
                        mb,
                        &item,
                        validations,
                        &validation_cursor,
                        item_start,
                        overlap_start,
                        overlap_end,
                        req_start,
                        fc,
                        0u,
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
                        1u,
#elif (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
                        (uint8_t)(mb->write_transaction_phase == 2u),
#else
                        0u,
#endif
                        &write_exception_code
                    );
                    if (write_status == -2) {
                        mb_log_callback_event(mb, MB_EVT_CALLBACK_SETTER_ERROR, fc, overlap_start, (uint16_t)(overlap_end - overlap_start + 1u));
                        return write_exception_code ? write_exception_code : (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE;
                    }
                    if (write_status == -3) {
                        return write_exception_code ? write_exception_code : (uint8_t)MB_STATUS_ILLEGAL_DATA_VALUE;
                    }
                    if (write_status != 0) {
                        return MB_STATUS_SLAVE_DEVICE_FAILURE;
                    }
                    curr = (uint32_t)overlap_end + 1u;
                    continue;
                }

                mb_accumulate_post_write_reg_range(mb, overlap_start, overlap_len);
                if (mb_get_reg_stage_value(mb, stage_bytes, &stage) != 0) {
                    return MB_STATUS_SLAVE_DEVICE_FAILURE;
                }
                write_status = mb_prepare_reg_item_write_wire_bytes(mb,
                                                                    &item,
                                                                    item_start,
                                                                    overlap_start,
                                                                    overlap_end,
                                                                    req_start,
                                                                    fc,
                                                                    stage,
                                                                    stage_bytes);
                if (write_status == -2) {
                    mb_log_callback_event(mb, MB_EVT_CALLBACK_GETTER_ERROR, fc, overlap_start, overlap_len);
                    return MB_GETTER_ERROR_EXC_CODE;
                }
                if (write_status == -3) {
                    return MB_STATUS_ILLEGAL_DATA_VALUE;
                }
                if (write_status != 0) {
                    return MB_STATUS_SLAVE_DEVICE_FAILURE;
                }

                write_status = mb_write_reg_item_bytes(
                    mb,
                    &item,
                    validations,
                    &validation_cursor,
                    req_start,
                    stage,
                    stage_bytes,
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
                    1u,
#elif (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
                    (uint8_t)(mb->write_transaction_phase == 2u),
#else
                    0u,
#endif
                    &write_exception_code
                );
                if (write_status == -2) {
                    mb_log_callback_event(mb, MB_EVT_CALLBACK_SETTER_ERROR, fc, item_start, item_len);
                    return write_exception_code ? write_exception_code : (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE;
                }
                if (write_status == -3) {
                    return write_exception_code ? write_exception_code : (uint8_t)MB_STATUS_ILLEGAL_DATA_VALUE;
                }
                if (write_status != 0) {
                    return MB_STATUS_SLAVE_DEVICE_FAILURE;
                }
            }

            curr = (uint32_t)overlap_end + 1u;
        }
    }

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    if (mb->write_transaction_phase == 1u) {
        mb->write_transaction_phase = 2u;
        if (mb_buffered_commit_reg_range(mb,
                                         tbl,
                                         access,
                                         first_relevant_idx,
                                         req_start,
                                         count) != 0) {
            return MB_STATUS_SLAVE_DEVICE_FAILURE;
        }
    }
#endif

    return MB_STATUS_OK;
}

uint8_t mb_table_write_regs(MbBase* mb,
                            const MbTableInfo* tbl,
                            const MbRegValidationTableInfo* validations,
                            const MbRegAccessTableInfo* access,
                            uint8_t fc,
                            uint16_t start_addr,
                            uint16_t count)
{
    uint8_t status = mb_validate_reg_write_range(mb,
                                                 tbl,
                                                 validations,
                                                 access,
                                                 fc,
                                                 start_addr,
                                                 count);

    if (status != MB_STATUS_OK) {
        return status;
    }

    return mb_apply_reg_write_range(mb,
                                    tbl,
                                    validations,
                                    access,
                                    fc,
                                    start_addr,
                                    count);
}

#undef MB_REG_WRITE_PASS_ATTR
#endif
