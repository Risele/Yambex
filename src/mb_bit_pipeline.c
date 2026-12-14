/*
 * Bit-table pipeline: FC1/FC2/FC5/FC15 storage, callbacks, validation, and
 * descriptor-range execution.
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
    (MB_HAVE_BIT_READ_CATEGORIES || MB_HAVE_BIT_WRITE_CATEGORIES)
static uint8_t mb_bit_log_frame_slave_or_unit(const MbBase* mb,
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

static void mb_bit_log_policy_event(MbBase* mb,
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
               mb_bit_log_frame_slave_or_unit(mb,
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
    mb_bit_log_policy_event((mb), (level), (id), (fc), (addr), (count))
#else
#define mb_log_evt(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#if MB_LOG_COMPILE_ERROR
#define mb_log_callback_event(mb, id, fc, address, quantity) \
    mb_bit_log_policy_event((mb), MB_LOG_LVL_ERROR, (id), (fc), (address), (quantity))
#else
#define mb_log_callback_event(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#if MB_HAVE_BIT_READ_CATEGORIES || MB_HAVE_BIT_WRITE_CATEGORIES
/**
 * @brief Maps wire byte index to native storage byte index based on configured endianness.
 * @param storage_bytes Size of native storage in bytes.
 * @param byte_index Wire-order byte index.
 * @return Native storage byte index corresponding to the given wire-order byte index.
 */
static uint16_t mb_native_storage_byte_index(uint16_t storage_bytes, uint16_t byte_index)
{
#if defined(MB_EXPECT_BIG_ENDIAN)
    return (uint16_t)(storage_bytes - 1u - byte_index);
#else
    (void)storage_bytes;
    return byte_index;
#endif
}

/**
 * @brief Returns fixed native byte width for bitfield scalar types.
 * @param bit_type Bitfield storage type selector.
 * @return fixed native byte width for bitfield scalar types.
 */
static uint8_t mb_bitfield_storage_bytes(MbBitType bit_type)
{
    switch (bit_type) {
        case MB_BIT_TYPE_BITFIELD8:
            return 1u;
        case MB_BIT_TYPE_BITFIELD16:
            return 2u;
        case MB_BIT_TYPE_BITFIELD32:
            return 4u;
        case MB_BIT_TYPE_BITFIELD64:
            return 8u;
        default:
            return 0u;
    }
}
#endif

/*
 * ============================================================================
 * BITFIELD BYTE-LEVEL COIL/DI ACCESS
 * ============================================================================
 */

/**
 * @brief Writes packed coil bytes into response payload at byte offset.
 *
 * mbWriteCoilBytesToResponse - Bulk write packed coil bytes to response buffer.
 * 
 * Used by FC1/FC2 handlers when reading bitfield data that's already
 * in packed byte format.
 * 
 * Avoids per-bit writes for multi-byte fields; direct byte copy to buffer.
 * @param mb Pointer to Modbus instance context.
 * @param start_byte Byte offset from packed coil payload start.
 * @param data Pointer to source or destination data buffer.
 * @param byte_count Number of packed bytes to copy/process.
 * @return 0 on success, -1 on invalid arguments or bounds violation.
 */
int8_t mbWriteCoilBytesToResponse(MbBase* mb, uint16_t start_byte,
                                   const uint8_t* data, uint16_t byte_count)
{
    uint16_t target_abs;
    uint16_t target_start;
    uint16_t payload_start;

    if (!data || byte_count == 0 || !mb || !mb->output_buffer) {
        return -1;
    }

    uint16_t coil_data_offset = mb_coil_data_offset(mb);

    if (!mb_u16_add_with_limit(mb->pdu_offset,
                               coil_data_offset,
                               mb->output_buffer_size,
                               &payload_start) ||
        !mb_u16_add_with_limit(payload_start,
                               start_byte,
                               mb->output_buffer_size,
                               &target_start) ||
        !mb_u16_add_with_limit(target_start,
                               byte_count,
                               mb->output_buffer_size,
                               &target_abs)) {
        return -1;
    }

    /* Extend buffer if needed (zero-fill before start_byte if sparse) */
    while (mb->output_buffer_length < target_abs) {
        if (mb->output_buffer_length >= mb->output_buffer_size) {
            return -1; /* Prevent overflow during extend */
        }
        mb->output_buffer[mb->output_buffer_length] = 0;
        mb->output_buffer_length++;
    }

    /* Copy coil bytes directly. */
    memcpy(&mb->output_buffer[target_start], data, byte_count);
    mb->output_buffer_length = target_abs;

    return 0;
}

/**
 * @brief Reads packed coil bytes from request payload into caller buffer.
 *
 * mbReadCoilBytesFromRequest - Bulk read packed coil bytes from request buffer.
 * 
 * Used by FC15 handler when writing bitfield data from request payload.
 * Coil data in FC15 starts at: request_pdu_offset + 5 (after address, count, byte_count)
 * @param mb Pointer to Modbus instance context.
 * @param start_byte Byte offset from packed coil payload start.
 * @param data Pointer to source or destination data buffer.
 * @param byte_count Number of packed bytes to copy/process.
 * @return 0 on success, -1 on invalid arguments or bounds violation.
 */
int8_t mbReadCoilBytesFromRequest(MbBase* mb, uint16_t start_byte,
                                   uint8_t* data, uint16_t byte_count)
{
    uint16_t source_abs;
    uint16_t payload_start;

    if (!mb || !data || byte_count == 0) {
        return -1;
    }

    if (!mb_u16_add_with_limit(mb->request_pdu_offset,
                               5u,
                               mb->request_buffer_length,
                               &payload_start) ||
        !mb_u16_add_with_limit(payload_start,
                               start_byte,
                               mb->request_buffer_length,
                               &source_abs) ||
        source_abs > mb->request_buffer_length ||
        byte_count > (uint16_t)(mb->request_buffer_length - source_abs)) {
        return -1;
    }
    return (mb_req_read_span(mb, source_abs, data, byte_count) == 0) ? 0 : -1;
}

#if defined(MB_FEATURE_ACCESS_CONTROL) && \
    (MB_HAVE_BIT_WRITE_CATEGORIES || (!defined(MB_DISABLE_READ_ACCESS_SPECIFIER) && MB_HAVE_BIT_READ_CATEGORIES))
static MbAccessLevel mb_find_bit_access_range(const MbBitAccessTableInfo* access,
                                              uint16_t first_addr,
                                              uint16_t bit_count,
                                              uint8_t write_access)
{
    MbAccessLevel required = (MbAccessLevel)0u;
    uint16_t req_end;
    uint16_t i;

    if (!access || !access->items || bit_count == 0u) {
        return (MbAccessLevel)0u;
    }

    req_end = (uint16_t)(first_addr + bit_count - 1u);
    i = mb_find_first_range_rule(access->items,
                                 access->count,
                                 (uint16_t)sizeof(MbBitAccessRule),
                                 first_addr);
    for (; i < access->count; i++) {
        MbBitAccessRule rule;
        uint16_t rule_end;
        MbAccessLevel level;

        MB_TABLE_READ(rule, access->items, i);
        if (rule.first_addr > req_end) {
            break;
        }
        rule_end = (uint16_t)(rule.first_addr + rule.bit_count - 1u);
        if (rule_end < first_addr) {
            continue;
        }

        level = write_access ? MB_BIT_ACCESS_WRITE(rule.access) : MB_BIT_ACCESS_READ(rule.access);
        if (level > required) {
            required = level;
        }
    }

    return required;
}
#endif

#if defined(MB_FEATURE_POST_WRITE_HOOKS) && MB_HAVE_BIT_WRITE_CATEGORIES
static void mb_accumulate_post_write_coil_range(MbBase* mb,
                                                uint16_t first_addr,
                                                uint16_t bit_count)
{
    const MbCoilPostWriteTableInfo* rules;
    uint16_t req_end;
    uint16_t i;

    if (!mb || !mb->reg_map || bit_count == 0u) {
        return;
    }

    rules = &mb->reg_map->coil_post_writes;
    if (!rules->items || rules->count == 0u) {
        return;
    }

    if (!mb_u16_range_end(first_addr, bit_count, &req_end)) {
        return;
    }

    i = mb_find_first_range_rule(rules->items,
                                 rules->count,
                                 (uint16_t)sizeof(MbCoilPostWriteRule),
                                 first_addr);
    for (; i < rules->count; i++) {
        MbCoilPostWriteRule rule;
        uint16_t rule_end;

        MB_TABLE_READ(rule, rules->items, i);
        if (!mb_u16_range_end(rule.first_addr, rule.bit_count, &rule_end)) {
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
#define mb_accumulate_post_write_coil_range(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

/**
 * @brief Writes single coil bit into response payload at logical bit index.
 *
 * mbWriteCoilToResponse - Write a single coil (bit) to response buffer.
 * 
 * Used by callbacks handling FC 1 (read coils) to build the response payload.
 * Coils are bit-packed: 8 coils per byte, LSB first.
 * 
 * Response format for FC 1:
 * [address][function_code][byte_count][coil_data_bytes...]
 * 
 * This function writes to coil_data_bytes area, automatically extending
 * the buffer as needed.
 * @param mb Pointer to Modbus instance context.
 * @param index Zero-based element index.
 * @param value Value to read/write or compare.
 */
void mbWriteCoilBitToResponse(MbBase* mb, uint16_t index, uint8_t value)
{
    /* Write one coil bit into the packed response payload. */
    /* Coil packing: 8 coils per byte, LSB first */
    if (!mb || !mb->output_buffer) {
        return;
    }
    
    uint16_t byte_index = index / 8;
    uint16_t bit_index = index % 8;
    
    /* Response layout (protocol-dependent):
     * RTU: [address(1)][function(1)][byte_count(1)][coil_data...]
     *      Coil byte 0 starts at offset 3
     * TCP: [function(1)][byte_count(1)][coil_data...]
     *      Coil byte 0 starts at offset 2 (no address byte in TCP PDU)
     */
    uint8_t* out = mb_out_ptr(mb);
    if (!out) {
        return; /* Output buffer pointer is NULL */
    }
    uint16_t data_start_offset = mb_coil_data_offset(mb);
    
    /* Use 32-bit intermediate to prevent overflow */
    uint16_t target_rel;
    uint16_t target_abs;
    if (mb->output_buffer_size == 0u ||
        !mb_u16_add_with_limit(data_start_offset, byte_index, UINT16_MAX, &target_rel) ||
        !mb_u16_add_with_limit(mb->pdu_offset,
                               target_rel,
                               (uint16_t)(mb->output_buffer_size - 1u),
                               &target_abs)) {
        return; /* Buffer overflow protection */
    }

    /* Extend buffer with zeros if needed */
    while (mb->output_buffer_length <= target_abs) {
        if (mb->output_buffer_length >= mb->output_buffer_size) {
            return; /* Prevent overflow during extend */
        }
        mb->output_buffer[mb->output_buffer_length++] = 0;
    }

    /* A new packed response byte may reuse an already-allocated output slot from a
     * previous shorter/longer response. Clear it on the first write into that byte
     * so stale bits from an earlier response cannot leak into the new FC1/FC2 data.
     */
    if (bit_index == 0u) {
        out[target_rel] = 0u;
    }

    /* Set or clear the bit */
    if (value) {
        out[target_rel] |= (1 << bit_index);
    } else {
        out[target_rel] &= ~(1 << bit_index);
    }
}



/**
 * @brief Writes multiple coil bits into response payload from byte source.
 *
 * mbWriteCoilsToResponse - Write multiple coils to response buffer.
 * 
 * Convenience function for writing a block of bit-packed coils.
 * 
 * PARAMETERS:
 * start  - Starting coil index in response
 * data   - Pointer to array of byte values (8 coils per byte, LSB first)
 * length - Number of coil bytes to write
 * @param mb Pointer to Modbus instance context.
 * @param start Start index/address in table or buffer.
 * @param data Pointer to source or destination data buffer.
 * @param length Number of elements or bytes to process.
 */
void mbWriteCoilsToResponse(MbBase* mb, uint16_t start, const uint8_t* data, uint16_t length)
{
    /* Copy packed coil bytes into response payload starting at byte index. */
    if (!mb || !data || !mb->output_buffer) {
        return;
    }
    
    for (uint16_t i = 0; i < length; i++) {
        uint8_t* out = mb_out_ptr(mb);
        if (!out) {
            return; /* Output buffer pointer is NULL */
        }
        uint16_t data_start_offset = mb_coil_data_offset(mb);
    
        /* Use 32-bit intermediate to prevent overflow */
        uint16_t byte_offset;
        uint16_t target_rel;
        uint16_t target_abs;

        if (mb->output_buffer_size == 0u ||
            !mb_u16_add_with_limit(start, i, UINT16_MAX, &byte_offset) ||
            !mb_u16_add_with_limit(data_start_offset, byte_offset, UINT16_MAX, &target_rel) ||
            !mb_u16_add_with_limit(mb->pdu_offset,
                                   target_rel,
                                   (uint16_t)(mb->output_buffer_size - 1u),
                                   &target_abs)) {
            break;
        }

        while (mb->output_buffer_length <= target_abs) {
            if (mb->output_buffer_length >= mb->output_buffer_size) {
                return;
            }
            mb->output_buffer[mb->output_buffer_length++] = 0;
        }

        out[target_rel] = data[i];
    }
}

/**
 * @brief Reads single coil value from request payload by bit index.
 *
 * mbReadCoilFromRequest - Read a single coil value from the request.
 * 
 * Used by callbacks handling FC 5/15 (write coils) to extract coil values
 * from the request payload.
 * 
 * Request format for FC 5/15:
 * [address][function_code][start_addr_hi][start_addr_lo]
 * [count_hi][count_lo][byte_count][coil_data...]
 * 
 * Coil data starts at byte 6 (0-indexed).
 * @param mb Pointer to Modbus instance context.
 * @param index Zero-based element index.
 * @return Requested coil bit value (0/1); 0 on invalid read.
 */
uint8_t mbReadCoilFromRequest(MbBase* mb, uint16_t index)
{
    /* Read one coil bit from request payload (write coils). */
    if (!mb) {
        return 0u;
    }
    uint8_t fc = mb_req_fc(mb);
    uint16_t byte_index = index / 8;
    uint16_t bit_index = index % 8;
    uint16_t data_byte_abs;

    if (fc == MB_FC_WRITE_SINGLE_COIL) {
        /* FC5: value is a 16-bit word at offset 2 (start_hi,start_lo,value_hi,value_lo) */
        uint16_t value_abs = (uint16_t)(mb->request_pdu_offset + 2);
        int ok = 0;
        uint16_t value = mb_req_read_u16(mb, value_abs, &ok);
        if (!ok) {
            return 0;
        }
        return (value == 0xFF00) ? 1u : 0u;
    }

    /* FC15: coil data relative to PDU starts at offset 5 (start_hi,start_lo,count_hi,count_lo,byte_count,coil_data...) */
    data_byte_abs = (uint16_t)(mb->request_pdu_offset + 5 + byte_index);

    {
        int ok = 0;
        uint8_t packed = mb_req_read_u8(mb, data_byte_abs, &ok);
        if (!ok) {
            return 0;
        }
        return (uint8_t)((packed >> bit_index) & 0x01u);
    }
}

/**
 * @brief Emits normalized log event with function code and address context.
 * @param fc Modbus function code.
 * @param addr Modbus start address.
 * @param count Number of coils/registers to process.
 * @param id Input parameter.
 * @param level Access level value.
 */
/**
 * @brief Returns required native storage size in bytes for a bit item type/length.
 * @param type Declared data or bitfield type.
 * @param bit_len Number of valid mapped bits.
 * @return required native storage size in bytes for a bit item type/length.
 */
#if MB_HAVE_BIT_READ_CATEGORIES || MB_HAVE_BIT_WRITE_CATEGORIES
static uint16_t mb_bit_callback_bit_count(MbBitType type);
static uint16_t mb_bit_scalar_count(MbBitType type, uint16_t bit_len);

static uint16_t mb_bit_storage_bytes(MbBitType type, uint16_t bit_len)
{
    uint16_t scalar_count;

    switch (type) {
        case MB_BIT_TYPE_BOOL:
            return bit_len;
        case MB_BIT_TYPE_BITFIELD8:
        case MB_BIT_TYPE_BITFIELD16:
        case MB_BIT_TYPE_BITFIELD32:
        case MB_BIT_TYPE_BITFIELD64:
            scalar_count = mb_bit_scalar_count(type, bit_len);
            return (uint16_t)(mb_bitfield_storage_bytes(type) * scalar_count);
        default:
            return 0u;
    }
}

/**
 * @brief Returns usable bit capacity for a bit item type/length combination.
 * @param type Declared data or bitfield type.
 * @param bit_len Number of valid mapped bits.
 * @return usable bit capacity for a bit item type/length combination.
 */
#if MB_HAVE_BIT_READ_CATEGORIES
static uint16_t mb_bit_storage_capacity(MbBitType type, uint16_t bit_len)
{
    uint16_t scalar_bits;

    switch (type) {
        case MB_BIT_TYPE_BOOL:
            return bit_len;
        case MB_BIT_TYPE_BITFIELD8:
        case MB_BIT_TYPE_BITFIELD16:
        case MB_BIT_TYPE_BITFIELD32:
        case MB_BIT_TYPE_BITFIELD64:
            scalar_bits = mb_bit_callback_bit_count(type);
            if (bit_len <= scalar_bits) {
                return scalar_bits;
            }
            return ((bit_len % scalar_bits) == 0u) ? bit_len : 0u;
        default:
            return 0u;
    }
}
#endif

/**
 * @brief Returns callback-visible scalar width for a bit item type.
 * @param type Declared data or bitfield type.
 * @return 1 for BOOL callbacks, scalar bit width for BITFIELD callbacks, or 0 on invalid type.
 */
static uint16_t mb_bit_callback_bit_count(MbBitType type)
{
    switch (type) {
        case MB_BIT_TYPE_BOOL:
            return 1u;
        case MB_BIT_TYPE_BITFIELD8:
            return 8u;
        case MB_BIT_TYPE_BITFIELD16:
            return 16u;
        case MB_BIT_TYPE_BITFIELD32:
            return 32u;
        case MB_BIT_TYPE_BITFIELD64:
            return 64u;
        default:
            return 0u;
    }
}

static uint16_t mb_bit_scalar_count(MbBitType type, uint16_t bit_len)
{
    uint16_t scalar_bits;

    if (bit_len == 0u) {
        return 0u;
    }
    if (type == MB_BIT_TYPE_BOOL) {
        return bit_len;
    }

    scalar_bits = mb_bit_callback_bit_count(type);
    if (scalar_bits == 0u) {
        return 0u;
    }
    if (bit_len <= scalar_bits) {
        return 1u;
    }
    return ((bit_len % scalar_bits) == 0u) ? (uint16_t)(bit_len / scalar_bits) : 0u;
}

/**
 * @brief Validates bit item type/length pair for internal processing.
 * @param item Input parameter.
 * @return 0 if item type/length are valid; otherwise -1.
 */
#if MB_HAVE_BIT_WRITE_CATEGORIES
static int mb_validate_bit_item_type(const MbCoilItem* item)
{
    if (!item || MB_BIT_ITEM_LEN(*item) == 0u) {
        return -1;
    }

    return (mb_bit_scalar_count(MB_BIT_ITEM_TYPE(*item), MB_BIT_ITEM_LEN(*item)) > 0u) ? 0 : -1;
}
#endif

/**
 * @brief Maps logical bit index to native-storage byte index with endianness handling.
 * @param storage_bytes Size of native storage in bytes.
 * @param bit_index Bit index inside mapped item.
 * @return Native-storage byte index for the specified bit index.
 */
static uint16_t mb_native_bitfield_byte_index(uint16_t storage_bytes, uint16_t bit_index)
{
    uint16_t byte_index = (uint16_t)(bit_index / 8u);
    return mb_native_storage_byte_index(storage_bytes, byte_index);
}
#endif

/**
 * @brief Reads one bit from native bitfield storage with endian-aware byte mapping.
 * @param storage Input parameter.
 * @param type Declared data or bitfield type.
 * @param bit_index Bit index inside mapped item.
 * @param bit_len Number of valid mapped bits.
 * @return Bit value at requested bit index (0 or 1).
 */
#if MB_HAVE_BIT_READ_CATEGORIES
static uint8_t mb_get_bit_from_native_storage(const uint8_t* storage,
                                              MbBitType type,
                                              uint16_t bit_index,
                                              uint16_t bit_len)
{
    (void)bit_len;

    if (type == MB_BIT_TYPE_BOOL) {
        return storage[bit_index] ? 1u : 0u;
    }

    {
        uint16_t byte_index = mb_native_bitfield_byte_index(mb_bit_storage_bytes(type, bit_len), bit_index);
        uint16_t bit_in_byte = (uint16_t)(bit_index % 8u);
        return (uint8_t)((storage[byte_index] >> bit_in_byte) & 0x01u);
    }
}
#endif

/**
 * @brief Writes one bit into native bitfield storage with endian-aware mapping.
 * @param storage Input parameter.
 * @param type Declared data or bitfield type.
 * @param bit_index Bit index inside mapped item.
 * @param value Value to read/write or compare.
 * @param bit_len Number of valid mapped bits.
 */
#if MB_HAVE_BIT_WRITE_CATEGORIES
static void mb_set_bit_in_native_storage(uint8_t* storage,
                                         MbBitType type,
                                         uint16_t bit_index,
                                         uint8_t value,
                                         uint16_t bit_len)
{
    if (type == MB_BIT_TYPE_BOOL) {
        storage[bit_index] = value ? 1u : 0u;
        return;
    }

    {
        uint16_t byte_index = mb_native_bitfield_byte_index(mb_bit_storage_bytes(type, bit_len), bit_index);
        uint8_t bit_mask = (uint8_t)(1u << (bit_index % 8u));

        if (value) {
            storage[byte_index] = (uint8_t)(storage[byte_index] | bit_mask);
        } else {
            storage[byte_index] = (uint8_t)(storage[byte_index] & (uint8_t)~bit_mask);
        }
    }
}
#endif

/**
 * @brief Returns writable value_ptr pointer for a bit item.
 * @param item Input parameter.
 * @return writable value_ptr pointer for a bit item.
 */
#if MB_HAVE_BIT_WRITE_CATEGORIES
static void* mb_bit_value_ptr_write_ptr(const MbCoilItem* item)
{
    if (!item) {
        return NULL;
    }
    return (void*)MB_BIT_ITEM_VALUE_PTR(*item);
}
#endif

/**
 * @brief Reads one logical bit from bit item via getter or value_ptriated storage.
 * @param mb Pointer to Modbus instance context.
 * @param item Input parameter.
 * @param bit_index Bit index inside mapped item.
 * @param out_value Input parameter.
 * @return 0 on success, -1 on read or validation error.
 */

typedef struct {
    uint16_t addr;
    mb_bit_len_t len;
    MbBitType type;
    const void* value_ptr;
    MbBitGetter getter;
} MbReadableBitView;

#if MB_HAVE_BIT_READ_CATEGORIES
static void mb_make_coil_read_view(const MbCoilItem* item, MbReadableBitView* view)
{
    if (!item || !view) {
        return;
    }

    view->addr = MB_COIL_ITEM_ADDR(*item);
    view->len = MB_COIL_ITEM_LEN(*item);
    view->type = MB_COIL_ITEM_TYPE(*item);
    view->value_ptr = MB_COIL_ITEM_VALUE_PTR(*item);
    view->getter = MB_COIL_ITEM_GETTER(*item);
}
#endif

#if MB_HAVE_BIT_READ_CATEGORIES
static void mb_make_di_read_view(const MbDiscreteInputItem* item, MbReadableBitView* view)
{
    if (!item || !view) {
        return;
    }

    view->addr = MB_DI_ITEM_ADDR(*item);
    view->len = MB_DI_ITEM_LEN(*item);
    view->type = MB_DI_ITEM_TYPE(*item);
    view->value_ptr = MB_DI_ITEM_VALUE_PTR(*item);
    view->getter = MB_DI_ITEM_GETTER(*item);
}
#endif

#if MB_HAVE_BIT_READ_CATEGORIES
static int mb_read_bit_view_bit(MbBase* mb, const MbReadableBitView* item, uint16_t bit_index, uint8_t* out_value)
{
    uint16_t item_len;
    uint16_t storage_bytes;
    uint8_t type;
    MbBitValue native;

    if (!mb || !item || !out_value) {
        return -1;
    }

    type = (uint8_t)item->type;
    item_len = item->len;
    if (type == MB_BIT_TYPE_BOOL) {
        if (item->getter) {
            MbBitValue bit_value;
            memset(&bit_value, 0, sizeof(bit_value));
            if (item->getter(item->addr, bit_index, &bit_value, 1u, mb->user_ctx) != 0) {
                MB_STATS_INC(mb, callback_errors);
                return -2;
            }
            *out_value = bit_value.bit ? 1u : 0u;
            return 0;
        }
        if (item->value_ptr) {
            const uint8_t* direct = (const uint8_t*)item->value_ptr;
            *out_value = direct[bit_index] ? 1u : 0u;
            return 0;
        }
        return -1;
    }

    storage_bytes = mb_bit_storage_bytes(item->type, item_len);
    if (storage_bytes == 0u || storage_bytes > sizeof(native.bytes)) {
        return -1;
    }
    memset(&native, 0, sizeof(native));

    if (item->getter) {
        uint16_t callback_bit_count = mb_bit_callback_bit_count(item->type);
        if (callback_bit_count == 0u ||
            item->getter(item->addr, 0u, &native, callback_bit_count, mb->user_ctx) != 0) {
            MB_STATS_INC(mb, callback_errors);
            return -2;
        }
    } else if (item->value_ptr) {
        memcpy(native.bytes, item->value_ptr, storage_bytes);
    } else {
        return -1;
    }

    *out_value = mb_get_bit_from_native_storage(native.bytes, item->type, bit_index, item_len);
    return 0;
}
#endif

/**
 * @brief Helper: validates or applies BITFIELD setter with RMW (Read-Modify-Write).
 *
 * Handles the RMW cycle for BITFIELD bit items:
 *   1. Get current value (via getter or value_ptr)
 *   2. Extract bits from request and apply to native buffer
 *   3. Call setter with specified is_validation_pass flag
 *
 * @param mb Pointer to Modbus instance context.
 * @param item Bit item (must be BITFIELD type, caller must verify).
 * @param overlap_start Start address of bits to write.
 * @param overlap_len Number of bits to write.
 * @param item_start Item start address.
 * @param item_len Item length in bits.
 * @param req_start Request start address (for indexing coil bits).
 * @param fc Modbus function code.
 * @param is_validation_pass 1 = validation pass, 0 = execution pass (PREVALIDATE policy only).
 * @param snapshot_offset For a buffered direct bitfield with a getter, offset of
 * the next partial scalar after the packed request. NULL for ordinary RMW.
 *
 * @return 0 on success, -1 on structural or capacity error, -2 on callback error,
 * -3 on request data error.
 */
#if MB_HAVE_BIT_WRITE_CATEGORIES
static int mb_handle_bitfield_rmw(MbBase* mb,
                                   const MbCoilItem* item,
                                   uint16_t overlap_start,
                                   uint16_t overlap_len,
                                   uint16_t item_start,
                                   uint16_t item_len,
                                   uint16_t req_start,
                                   uint8_t fc,
                                   uint8_t is_validation_pass,
                                   uint8_t* out_exception_code,
                                   size_t* snapshot_offset)
{
    const uint8_t* read_base;
    uint8_t* write_base;
    uint16_t scalar_bits;
    uint16_t scalar_bytes;
    uint16_t callback_bit_count;
    uint16_t first_scalar;
    uint16_t last_scalar;

    callback_bit_count = mb_bit_callback_bit_count(MB_BIT_ITEM_TYPE(*item));
    scalar_bits = callback_bit_count;
    scalar_bytes = mb_bitfield_storage_bytes(MB_BIT_ITEM_TYPE(*item));
    if (scalar_bits == 0u || scalar_bytes == 0u || scalar_bytes > sizeof(((MbBitValue*)0)->bytes)) {
        return -1;
    }
    if (mb_bit_scalar_count(MB_BIT_ITEM_TYPE(*item), item_len) == 0u) {
        return -1;
    }

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    if (mb->write_transaction_phase == 1u && !MB_BIT_ITEM_SETTER(*item) && !snapshot_offset) {
        return MB_BIT_ITEM_VALUE_PTR(*item) ? 0 : -1;
    }
#else
    (void)snapshot_offset;
#endif

    read_base = (const uint8_t*)MB_BIT_ITEM_VALUE_PTR(*item);
    write_base = (uint8_t*)mb_bit_value_ptr_write_ptr(item);
    first_scalar = (uint16_t)((overlap_start - item_start) / scalar_bits);
    last_scalar = (uint16_t)((overlap_start - item_start + overlap_len - 1u) / scalar_bits);

    for (uint16_t scalar_index = first_scalar; scalar_index <= last_scalar; scalar_index++) {
        MbBitValue native;
        uint16_t scalar_start = (uint16_t)(item_start + (uint16_t)(scalar_index * scalar_bits));
        uint32_t scalar_end = (uint32_t)scalar_start + scalar_bits - 1u;
        uint16_t item_end = (uint16_t)(item_start + item_len - 1u);
        uint16_t scalar_overlap_start = (overlap_start > scalar_start) ? overlap_start : scalar_start;
        uint16_t overlap_end = (uint16_t)(overlap_start + overlap_len - 1u);
        uint16_t scalar_overlap_end = (overlap_end < scalar_end) ? overlap_end : (uint16_t)scalar_end;
        uint16_t scalar_overlap_len;
        MbBitGetter getter = MB_BIT_ITEM_GETTER(*item);
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED) && defined(MB_FEATURE_BIT_CALLBACKS)
        uint8_t* snapshot = NULL;
#endif

        if (scalar_overlap_end > item_end) {
            scalar_overlap_end = item_end;
        }
        scalar_overlap_len = (uint16_t)(scalar_overlap_end - scalar_overlap_start + 1u);

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED) && defined(MB_FEATURE_BIT_CALLBACKS)
        if (snapshot_offset) {
            if (scalar_overlap_len < scalar_bits) {
                if (*snapshot_offset > sizeof(mb->write_transaction_window) - scalar_bytes) {
                    return -1;
                }
                snapshot = mb->write_transaction_window + *snapshot_offset;
                *snapshot_offset += scalar_bytes;
            }
            if (mb->write_transaction_phase == 2u) {
                /* A full overwrite needs only the packed request. */
                getter = NULL;
            }
        }
#endif
        memset(&native, 0, sizeof(native));

        /* Step 1: Read current scalar value for RMW. */
        if (getter) {
            if (getter(item_start, (uint16_t)(scalar_start - item_start), &native, callback_bit_count, mb->user_ctx) != 0) {
                MB_STATS_INC(mb, callback_errors);
                return -2;
            }
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED) && defined(MB_FEATURE_BIT_CALLBACKS)
            if (snapshot_offset) {
                if (snapshot) {
                    memcpy(snapshot, native.bytes, scalar_bytes);
                }
                continue;
            }
        } else if (snapshot_offset) {
            if (snapshot) {
                memcpy(native.bytes, snapshot, scalar_bytes);
            }
#endif
        } else if (read_base) {
            memcpy(native.bytes, read_base + (size_t)scalar_index * scalar_bytes, scalar_bytes);
        } else {
            /* Full overwrite without getter requires a complete scalar write. */
            uint8_t is_full_write = (uint8_t)((scalar_overlap_start == scalar_start &&
                                               scalar_overlap_len == scalar_bits) ? 1u : 0u);
            if (!is_full_write) {
                return -1;
            }
            /* native buffer already zeroed, proceed with applying request bits. */
        }

        /* Step 2: Apply bits from request to the scalar buffer. */
        for (uint16_t i = 0u; i < scalar_overlap_len; i++) {
            uint16_t bit_addr = (uint16_t)(scalar_overlap_start + i);
            int ok = 0;
            uint8_t bit = mb_get_req_coil_bit(mb, fc, (uint16_t)(bit_addr - req_start), &ok);
            if (!ok) {
                return -3;
            }
            mb_set_bit_in_native_storage(native.bytes,
                                         MB_BIT_ITEM_TYPE(*item),
                                         (uint16_t)(bit_addr - scalar_start),
                                         bit,
                                         scalar_bits);
        }

        /* Step 3: Call setter for this scalar (always pass is_validation_pass flag). */
        if (MB_BIT_ITEM_SETTER(*item)) {
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
            if (mb->write_transaction_phase == 2u) {
                continue;
            }
#endif
            int setter_status = MB_BIT_ITEM_SETTER(*item)(item_start,
                                                          (uint16_t)(scalar_start - item_start),
                                                          &native,
                                                          callback_bit_count,
                                                          is_validation_pass,
                                                          mb->user_ctx);
            if (setter_status != 0) {
                MB_STATS_INC(mb, callback_errors);
                if (out_exception_code) {
                    *out_exception_code = mb_map_setter_error_to_exception(setter_status);
                }
                return -2;
            }
        } else if (write_base) {
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
            if (mb->write_transaction_phase == 1u) {
                continue;
            }
#endif
            memcpy(write_base + (uint16_t)(scalar_index * scalar_bytes), native.bytes, scalar_bytes);
        } else {
            return -1;
        }
    }

    return 0;
}
#endif

/**
 * @brief Writes a bit subrange into bit item via setter/value_ptr with policy checks.
 * @param mb Pointer to Modbus instance context.
 * @param item Input parameter.
 * @param overlap_start Input parameter.
 * @param overlap_len Input parameter.
 * @param req_start Input parameter.
 * @param fc Modbus function code.
 * @return 0 on success, -1 on write or validation error.
 */
#if MB_HAVE_BIT_WRITE_CATEGORIES
static int mb_write_bit_item_range(MbBase* mb,
                                   const MbCoilItem* item,
                                   uint16_t overlap_start,
                                   uint16_t overlap_len,
                                   uint16_t req_start,
                                   uint8_t fc,
                                   uint8_t* out_exception_code)
{
    uint16_t item_start;
    uint16_t item_len;
    uint8_t type;

    if (!mb || !item) {
        return -1;
    }

    item_start = MB_BIT_ITEM_ADDR(*item);
    item_len = MB_BIT_ITEM_LEN(*item);
    type = (uint8_t)MB_BIT_ITEM_TYPE(*item);

    if (type == MB_BIT_TYPE_BOOL) {
        uint16_t i;
        if (MB_BIT_ITEM_SETTER(*item)) {
            for (i = 0u; i < overlap_len; i++) {
                int ok = 0;
                uint8_t bit = mb_get_req_coil_bit(mb, fc, (uint16_t)(overlap_start - req_start + i), &ok);
                MbBitValue bit_value;
                if (!ok) {
                    return -3;
                }
                memset(&bit_value, 0, sizeof(bit_value));
                bit_value.bit = bit ? 1u : 0u;
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
                if (mb->write_transaction_phase == 2u) {
                    continue;
                }
#endif
                int setter_status = MB_BIT_ITEM_SETTER(*item)(item_start,
                                                              (uint16_t)(overlap_start + i - item_start),
                                                              &bit_value,
                                                              1u,
                                                              0,
                                                              mb->user_ctx);
                if (setter_status != 0) {
                    MB_STATS_INC(mb, callback_errors);
                    if (out_exception_code) {
                        *out_exception_code = mb_map_setter_error_to_exception(setter_status);
                    }
                    return -2;
                }
            }
            return 0;
        }
        if (MB_BIT_ITEM_VALUE_PTR(*item)) {
            uint8_t* direct = (uint8_t*)mb_bit_value_ptr_write_ptr(item);
            if (!direct) {
                return -1;
            }
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
            if (mb->write_transaction_phase == 1u) {
                return 0;
            }
#endif
            for (i = 0u; i < overlap_len; i++) {
                int ok = 0;
                uint8_t bit = mb_get_req_coil_bit(mb, fc, (uint16_t)(overlap_start - req_start + i), &ok);
                if (!ok) {
                    return -3;
                }
                direct[(overlap_start - item_start) + i] = bit ? 1u : 0u;
            }
            return 0;
        }
        return -1;
    }

    if (mb_bit_scalar_count(MB_BIT_ITEM_TYPE(*item), item_len) == 0u) {
        return -1;
    }

    /* Handle BITFIELD RMW (validation pass is always 0 here; pre-validation was separate loop). */
    int rmw_result = mb_handle_bitfield_rmw(mb, item, overlap_start, overlap_len,
                                             item_start, item_len, req_start, fc, 0, out_exception_code, NULL);
    return rmw_result;
}
#endif

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED) && MB_HAVE_BIT_WRITE_CATEGORIES
#if defined(MB_FEATURE_BIT_CALLBACKS)
static int mb_direct_bitfield_has_getter(const MbCoilItem* item)
{
    return MB_BIT_ITEM_TYPE(*item) != MB_BIT_TYPE_BOOL &&
           !MB_BIT_ITEM_SETTER(*item) && MB_BIT_ITEM_GETTER(*item);
}
#endif

static int mb_buffered_direct_bit_range(MbBase* mb,
                                        const MbTableInfo* tbl,
                                        const MbBitAccessTableInfo* access,
                                        uint16_t first_relevant_idx,
                                        uint16_t req_start,
                                        uint16_t count,
                                        uint8_t fc)
{
    uint16_t req_end = (uint16_t)(req_start + count - 1u);
    uint32_t curr = req_start;
    uint16_t idx;
#if defined(MB_FEATURE_BIT_CALLBACKS)
    size_t snapshot_offset = mb->write_transaction_window_length;
#endif

#if !defined(MB_FEATURE_ACCESS_CONTROL)
    (void)access;
#endif

    for (idx = first_relevant_idx; idx < tbl->count && curr <= req_end; idx++) {
        MbCoilItem item;
        uint16_t item_start;
        uint16_t item_len;
        uint16_t item_end;
        uint16_t overlap_start;
        uint16_t overlap_end;
        uint16_t overlap_len;
        uint8_t is_partial;
        uint8_t exception_code = 0u;

        MB_TABLE_READ(item, (const MbCoilItem*)tbl->items, idx);
        item_start = MB_BIT_ITEM_ADDR(item);
        item_len = MB_BIT_ITEM_LEN(item);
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
        is_partial = (uint8_t)((item_len > 1u &&
                                (overlap_start > item_start || overlap_end < item_end)) ? 1u : 0u);

#if defined(MB_FEATURE_ACCESS_CONTROL)
        if (mb->write_access_level <
            mb_find_bit_access_range(access, overlap_start, overlap_len, 1u)) {
#if defined(MB_ACCESS_DENY_WRITE_IGNORE)
            curr = (uint32_t)overlap_end + 1u;
            continue;
#else
            return -1;
#endif
        }
#endif
#if defined(MB_FEATURE_FULL_ACCESS_POLICY)
        if (is_partial && MB_BIT_ITEM_WRITE_FULL(item)) {
#if defined(MB_FULL_WRITE_SKIP_PARTIAL)
            curr = (uint32_t)overlap_end + 1u;
            continue;
#else
            return -1;
#endif
        }
#else
        (void)is_partial;
#endif

        curr = (uint32_t)overlap_end + 1u;
#if defined(MB_FEATURE_BIT_CALLBACKS)
        if (mb_direct_bitfield_has_getter(&item)) {
#if defined(MB_FEATURE_ACCESS_CONTROL)
            MbAccessLevel level = mb->write_access_level;
#endif
            int status = mb_handle_bitfield_rmw(mb, &item, overlap_start, overlap_len, item_start, item_len,
                                                req_start, fc, 0u, &exception_code, &snapshot_offset);
            if (status == -2) {
                mb_log_callback_event(mb, MB_EVT_CALLBACK_GETTER_ERROR, fc, overlap_start, overlap_len);
            }
            if (status != 0) {
                return -1;
            }
#if defined(MB_FEATURE_ACCESS_CONTROL)
            if (mb->write_access_level != level) {
                return -1;
            }
#endif
            continue;
        }
#endif
        if (mb->write_transaction_phase == 2u && !MB_BIT_ITEM_SETTER(item) &&
            mb_write_bit_item_range(mb,
                                    &item,
                                    overlap_start,
                                    overlap_len,
                                    req_start,
                                    fc,
                                    &exception_code) != 0) {
            return -1;
        }
    }

#if defined(MB_FEATURE_HOLES) && defined(MB_HOLES_WRITE_IGNORE)
    return 0; /* The request may end in an allowed gap. */
#else
    return curr > req_end ? 0 : -1;
#endif
}
#endif

#if MB_HAVE_BIT_WRITE_CATEGORIES && MB_RUNTIME_COIL_VALIDATION_USER
static int mb_call_coil_value_validator(MbCoilValueValidator validator,
                                        const MbCoilItem* item,
                                        uint16_t bit_addr,
                                        uint8_t value,
                                        void* user_ctx)
{
    MbCoilValidationContext validation_ctx;
    int validation_status;

    if (!validator || !item) {
        return -1;
    }

    validation_ctx.descriptor_addr = MB_BIT_ITEM_ADDR(*item);
    validation_ctx.item_addr = bit_addr;
    validation_ctx.offset = (uint16_t)(bit_addr - MB_BIT_ITEM_ADDR(*item));
    validation_ctx.type = MB_BIT_ITEM_TYPE(*item);
    validation_ctx.bit_count = MB_BIT_ITEM_LEN(*item);
    validation_ctx.value = value ? 1u : 0u;
    validation_ctx.user_ctx = user_ctx;

    validation_status = validator(&validation_ctx);
    if (validation_status != 0) {
        return (int)mb_map_setter_error_to_exception(validation_status);
    }
    return 0;
}
#endif

#if MB_HAVE_BIT_READ_CATEGORIES
/**
 * @brief Executes bit-table read over requested range with holes/access/partial policies.
 * @param mb Pointer to Modbus instance context.
 * @param tbl Pointer to table metadata/descriptor.
 * @param fc Modbus function code.
 * @param start_addr Input parameter.
 * @param count Number of coils/registers to process.
 * @return Modbus status code (MB_STATUS_OK on success).
 */
uint8_t mb_table_read_bits(MbBase* mb,
                                  const MbTableInfo* tbl,
                                  const MbBitAccessTableInfo* access,
                                  uint8_t fc,
                                  uint16_t start_addr,
                                  uint16_t count,
                                  uint8_t is_discrete_input_table)
{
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
                                        is_discrete_input_table
                                            ? (uint16_t)sizeof(MbDiscreteInputItem)
                                            : (uint16_t)sizeof(MbCoilItem));
         idx < tbl->count && curr <= req_end;
         idx++) {
        MbReadableBitView item;
        uint16_t item_start;
        uint16_t item_len;
        uint16_t item_end;

        memset(&item, 0, sizeof(item));
        if (is_discrete_input_table) {
            MbDiscreteInputItem raw_item;
            MB_TABLE_READ(raw_item, (const MbDiscreteInputItem*)tbl->items, idx);
            mb_make_di_read_view(&raw_item, &item);
        } else {
            MbCoilItem raw_item;
            MB_TABLE_READ(raw_item, (const MbCoilItem*)tbl->items, idx);
            mb_make_coil_read_view(&raw_item, &item);
        }
        if (item.len == 0u || item.len > mb_bit_storage_capacity(item.type, item.len)) {
            return MB_STATUS_SLAVE_DEVICE_FAILURE;
        }

        item_start = item.addr;
        item_len = item.len;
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
            mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_READ, MB_LOG_LVL_WARN);
            {
                uint8_t fill = (uint8_t)(MB_HOLES_READ_FILL_WORD & 0x01u);
                uint16_t i;
                for (i = 0u; i < gap_len; i++) {
                    uint16_t resp_index = (uint16_t)(gap_start - req_start + i);
                    mbWriteCoilBitToResponse(mb, resp_index, fill);
                }
            }
#else
            mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_READ, MB_LOG_LVL_WARN);
            return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
            curr = (uint32_t)gap_end + 1u;
            if (curr > req_end) {
                break;
            }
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
            (void)is_partial;

#if defined(MB_FEATURE_ACCESS_CONTROL) && !defined(MB_DISABLE_READ_ACCESS_SPECIFIER)
            if (mb->read_access_level < mb_find_bit_access_range(access, overlap_start, overlap_len, 0u)) {
#if defined(MB_ACCESS_DENY_READ_CONST_WORD)
                mb_log_evt(mb, fc, overlap_start, overlap_len, MB_EVT_ACCESS_DENIED_READ, MB_LOG_LVL_WARN);
                {
                    uint8_t fill = (uint8_t)(MB_ACCESS_DENY_READ_CONST_WORD & 0x01u);
                    uint16_t i;
                    for (i = 0u; i < overlap_len; i++) {
                        uint16_t resp_index = (uint16_t)(overlap_start - req_start + i);
                        mbWriteCoilBitToResponse(mb, resp_index, fill);
                    }
                }
                curr = (uint32_t)overlap_end + 1u;
                continue;
#else
                mb_log_evt(mb, fc, overlap_start, overlap_len, MB_EVT_ACCESS_DENIED_READ, MB_LOG_LVL_WARN);
                return MB_ACCESS_DENY_READ_EXC_CODE;
#endif
            }
#endif
            if (item.type == MB_BIT_TYPE_BOOL) {
                for (uint16_t i = 0u; i < overlap_len; i++) {
                    uint16_t bit_index = (uint16_t)(overlap_start - item_start + i);
                    uint16_t resp_index = (uint16_t)(overlap_start - req_start + i);
                    uint8_t bit_value = 0u;
                    int bit_status = mb_read_bit_view_bit(mb, &item, bit_index, &bit_value);

                    if (bit_status == -2) {
                        mb_log_callback_event(mb, MB_EVT_CALLBACK_GETTER_ERROR, fc, overlap_start, overlap_len);
                        return MB_GETTER_ERROR_EXC_CODE;
                    }
                    if (bit_status != 0) {
                        return MB_STATUS_SLAVE_DEVICE_FAILURE;
                    }

                    mbWriteCoilBitToResponse(mb, resp_index, bit_value);
                }
            } else {
                uint16_t callback_bit_count = mb_bit_callback_bit_count(item.type);
                uint16_t scalar_bits = callback_bit_count;
                uint16_t scalar_bytes = mb_bitfield_storage_bytes(item.type);
                uint16_t first_scalar;
                uint16_t last_scalar;

                if (callback_bit_count == 0u ||
                    scalar_bytes == 0u ||
                    scalar_bytes > sizeof(((MbBitValue*)0)->bytes) ||
                    mb_bit_scalar_count(item.type, item_len) == 0u) {
                    return MB_STATUS_SLAVE_DEVICE_FAILURE;
                }
                first_scalar = (uint16_t)((overlap_start - item_start) / scalar_bits);
                last_scalar = (uint16_t)((overlap_end - item_start) / scalar_bits);

                for (uint16_t scalar_index = first_scalar; scalar_index <= last_scalar; scalar_index++) {
                    MbBitValue native;
                    uint16_t scalar_start = (uint16_t)(item_start + (uint16_t)(scalar_index * scalar_bits));
                    /* A partial last scalar can extend past address 65535. */
                    uint32_t scalar_end = (uint32_t)scalar_start + scalar_bits - 1u;
                    uint16_t scalar_overlap_start = (overlap_start > scalar_start) ? overlap_start : scalar_start;
                    uint16_t scalar_overlap_end = (overlap_end < scalar_end) ? overlap_end : (uint16_t)scalar_end;

                    memset(&native, 0, sizeof(native));

                    if (item.getter) {
                        if (item.getter(item_start,
                                        (uint16_t)(scalar_start - item_start),
                                        &native,
                                        callback_bit_count,
                                        mb->user_ctx) != 0) {
                            MB_STATS_INC(mb, callback_errors);
                            mb_log_callback_event(mb, MB_EVT_CALLBACK_GETTER_ERROR, fc, overlap_start, overlap_len);
                            return MB_GETTER_ERROR_EXC_CODE;
                        }
                    } else if (item.value_ptr) {
                        const uint8_t* direct = (const uint8_t*)item.value_ptr;
                        memcpy(native.bytes, direct + (uint16_t)(scalar_index * scalar_bytes), scalar_bytes);
                    } else {
                        return MB_STATUS_SLAVE_DEVICE_FAILURE;
                    }

                    for (uint32_t bit_addr = scalar_overlap_start; bit_addr <= scalar_overlap_end; bit_addr++) {
                        uint16_t resp_index = (uint16_t)(bit_addr - req_start);
                        uint8_t bit_value = mb_get_bit_from_native_storage(native.bytes,
                                                                           item.type,
                                                                           (uint16_t)(bit_addr - scalar_start),
                                                                           scalar_bits);

                        mbWriteCoilBitToResponse(mb, resp_index, bit_value);
                    }
                }
            }

            curr = (uint32_t)overlap_end + 1u;
        }
    }

    if (curr <= req_end) {
        uint16_t gap_start = curr;
        uint16_t gap_end = req_end;
        uint16_t gap_len = (uint16_t)(gap_end - gap_start + 1u);
        (void)gap_len;
#if defined(MB_FEATURE_HOLES)
        mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_READ, MB_LOG_LVL_WARN);
        {
            uint8_t fill = (uint8_t)(MB_HOLES_READ_FILL_WORD & 0x01u);
            uint16_t i;
            for (i = 0u; i < gap_len; i++) {
                uint16_t resp_index = (uint16_t)(gap_start - req_start + i);
                mbWriteCoilBitToResponse(mb, resp_index, fill);
            }
        }
#else
        mb_log_evt(mb, fc, gap_start, gap_len, MB_EVT_HOLE_READ, MB_LOG_LVL_WARN);
        return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
    }

    return MB_STATUS_OK;
}
#endif

#if MB_HAVE_BIT_WRITE_CATEGORIES
/**
 * @brief Executes bit-table write over requested range with holes/access/partial policies.
 * 
 * ARCHITECTURE: Two-pass validation and execution
 *   Phase 1 (Validation Loop): Check address/access/policy, validate setters (pre-validation)
 *   Phase 2 (Execution Loop): Apply writes to storage
 *
 * SETTER VALIDATION (with MB_WRITE_POLICY_PREVALIDATE):
 *   BOOL type: Call setter per-bit with is_validation_pass=1 (validate), then is_validation_pass=0 (apply)
 *   BITFIELD type: Use helper mb_handle_bitfield_rmw() with is_validation_pass=1 (validate), then =0 (apply)
 *   - Pre-validation pass: Setter validates without side effects
 *   - Execution pass: Setter applies value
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
 * @param count Number of coils/registers to process.
 * @return Modbus status code (MB_STATUS_OK on success).
 */
uint8_t mb_table_write_bits(MbBase* mb,
                                   const MbTableInfo* tbl,
                                   const MbBitAccessTableInfo* access,
                                   const MbCoilValidationTableInfo* validations,
                                   uint8_t fc,
                                   uint16_t start_addr,
                                   uint16_t count)
{
#if MB_RUNTIME_COIL_VALUE_VALIDATION
    uint16_t validation_cursor = UINT16_MAX;
#endif
    uint16_t req_start = start_addr;
    uint16_t req_end = (uint16_t)(start_addr + count - 1u);
    uint32_t curr;
    uint16_t idx;
    uint16_t first_relevant_idx;
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED) && defined(MB_FEATURE_BIT_CALLBACKS)
    uint8_t needs_getter_pass = 0u;
#endif

    /* Deferred setter validation error: collect all address/access/policy errors first,
     * return setter error only after confirming all requests are fundamentally valid.
     * This ensures address problems are always reported before value problems.
     */
    uint8_t have_setter_fail = 0u;
    uint8_t setter_fail_code = (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE;

#if !defined(MB_FEATURE_ACCESS_CONTROL)
    (void)access;
#endif
    (void)validations;

    if (mb_outer_range_violation(tbl, start_addr, count)) {
        mb_log_evt(mb, fc, start_addr, count, MB_EVT_OUTER_RANGE_WRITE, MB_LOG_LVL_ERROR);
        return MB_STATUS_ILLEGAL_DATA_ADDRESS;
    }

    first_relevant_idx = mb_find_first_descriptor(tbl,
                                                  req_start,
                                                  (uint16_t)sizeof(MbCoilItem));
    curr = req_start;
    for (idx = first_relevant_idx; idx < tbl->count && curr <= req_end; idx++) {
        MbCoilItem item;
        uint16_t item_start;
        uint16_t item_len;
        uint16_t item_end;

        MB_TABLE_READ(item, (const MbCoilItem*)tbl->items, idx);
        if (mb_validate_bit_item_type(&item) != 0) {
            return MB_STATUS_SLAVE_DEVICE_FAILURE;
        }

        item_start = MB_BIT_ITEM_ADDR(item);
        item_len = MB_BIT_ITEM_LEN(item);
        item_end = (uint16_t)(item_start + item_len - 1u);

        if (item_start > req_end) {
            break;
        }
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED) && defined(MB_FEATURE_BIT_CALLBACKS)
        if (mb_direct_bitfield_has_getter(&item)) {
            needs_getter_pass = 1u;
        }
#endif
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
            (void)is_partial;

#if defined(MB_FEATURE_ACCESS_CONTROL)
            if (mb->write_access_level < mb_find_bit_access_range(access, overlap_start, overlap_len, 1u)) {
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
            if (is_partial && MB_BIT_ITEM_WRITE_FULL(item)) {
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

#if MB_RUNTIME_COIL_VALUE_VALIDATION
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
            if (mb->write_transaction_phase != 2u)
#endif
            {
                uint8_t validator_failed = 0u;
                uint16_t i;

                for (i = 0u; i < overlap_len; i++) {
                    uint16_t bit_addr = (uint16_t)(overlap_start + i);
                    uint8_t bit = 0u;
                    uint8_t bit_loaded = 0u;
                    uint16_t rule_idx;

                    if (!validations || !validations->items) {
                        continue;
                    }

                    rule_idx = mb_validation_start(validations->items, validations->count,
                                                   sizeof(*validations->items), validations->max_span,
                                                   bit_addr, &validation_cursor);
                    for (; rule_idx < validations->count; rule_idx++) {
                        MbCoilValidationRule validation_rule;
                        uint16_t rule_end;
                        int validation_status;

                        MB_TABLE_READ(validation_rule, validations->items, rule_idx);
                        if (bit_addr < validation_rule.first_addr) {
                            break;
                        }
                        rule_end = (uint16_t)(validation_rule.first_addr + validation_rule.bit_count - 1u);
                        if (bit_addr > rule_end) {
                            continue;
                        }

                        if (!bit_loaded) {
                            int ok = 0;
                            bit = mb_get_req_coil_bit(mb,
                                                      fc,
                                                      (uint16_t)(overlap_start - req_start + i),
                                                      &ok);
                            if (!ok) {
                                return MB_STATUS_ILLEGAL_DATA_VALUE;
                            }
                            bit_loaded = 1u;
                        }

                        if (validation_rule.kind == (uint8_t)MB_COIL_VALIDATION_USER) {
#if MB_RUNTIME_COIL_VALIDATION_USER
                            validation_status = mb_call_coil_value_validator(validation_rule.validate.user,
                                                                             &item,
                                                                             bit_addr,
                                                                             bit ? 1u : 0u,
                                                                             mb->user_ctx);
#else
                            return MB_STATUS_SLAVE_DEVICE_FAILURE;
#endif
                        } else if (validation_rule.kind == (uint8_t)MB_COIL_VALIDATION_MASK) {
#if MB_RUNTIME_COIL_VALIDATION_MASK
                            uint16_t bit_offset = (uint16_t)(bit_addr - validation_rule.first_addr);
                            uint64_t allowed_bit = (uint64_t)1u << bit_offset;

                            validation_status = (bit && ((validation_rule.validate.mask & allowed_bit) == 0u)) ?
                                                    MB_SETTER_ERROR :
                                                    MB_SETTER_OK;
#else
                            return MB_STATUS_SLAVE_DEVICE_FAILURE;
#endif
                        } else {
#if MB_RUNTIME_COIL_VALIDATION_VALUE
                            validation_status = validation_rule.validate.value((uint16_t)(overlap_start + i),
                                                                               mb->user_ctx,
                                                                               bit ? 1u : 0u);
#else
                            return MB_STATUS_SLAVE_DEVICE_FAILURE;
#endif
                        }
                        if (validation_status != 0) {
                            if (validation_rule.kind != (uint8_t)MB_COIL_VALIDATION_MASK) {
                                MB_STATS_INC(mb, callback_errors);
                            }
                            mb_log_callback_event(mb, MB_EVT_CALLBACK_SETTER_ERROR, fc, overlap_start, overlap_len);
                            have_setter_fail = 1u;
                            validator_failed = 1u;
                            if (setter_fail_code == (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE) {
                                setter_fail_code = mb_map_setter_error_to_exception(validation_status);
                            }
                            break;
                        }
                    }
                }

                if (validator_failed) {
                    curr = (uint32_t)overlap_end + 1u;
                    continue;
                }
            }
#endif

            /* PREVALIDATE policy: validate setter before any writes are committed.
             * Bit setters support the same two-pass validation as register setters:
             * pre-validation loop with is_validation_pass=1, then execution with is_validation_pass=0.
             * We defer validation errors to ensure address/access/policy take priority.
             */
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
            if (MB_BIT_ITEM_SETTER(item)) {
                uint8_t bit_type = (uint8_t)MB_BIT_ITEM_TYPE(item);
                
                if (bit_type == MB_BIT_TYPE_BOOL) {
                    /* For BOOL type: validate each individual bit value. */
                    uint16_t i;
                    for (i = 0u; i < overlap_len; i++) {
                        int ok = 0;
                        uint8_t bit = mb_get_req_coil_bit(mb, fc, (uint16_t)(overlap_start - req_start + i), &ok);
                        MbBitValue bit_value;
                        if (!ok) {
                            return MB_STATUS_ILLEGAL_DATA_VALUE;
                        }
                        memset(&bit_value, 0, sizeof(bit_value));
                        bit_value.bit = bit ? 1u : 0u;
                        {
                            int setter_status = MB_BIT_ITEM_SETTER(item)(item_start,
                                                                         (uint16_t)(overlap_start + i - item_start),
                                                                         &bit_value,
                                                                         1u,
                                                                         1,
                                                                         mb->user_ctx);
                            if (setter_status != 0) {
                            MB_STATS_INC(mb, callback_errors);
                            mb_log_callback_event(mb, MB_EVT_CALLBACK_SETTER_ERROR, fc, overlap_start, overlap_len);
                            have_setter_fail = 1u;
                                if (setter_fail_code == (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE) {
                                    setter_fail_code = mb_map_setter_error_to_exception(setter_status);
                                }
                            }
                        }
                    }
                } else {
                    /* For BITFIELD types: use helper to do RMW with validation pass. */
                    uint8_t write_exception_code = 0u;
                    int rmw_result = mb_handle_bitfield_rmw(mb, &item, overlap_start, overlap_len,
                                                             item_start, item_len, req_start, fc, 1, &write_exception_code, NULL);
                    if (rmw_result == -3) {
                        return MB_STATUS_ILLEGAL_DATA_VALUE;
                    }
                    if (rmw_result == -2) {
                        /* Setter error from validation pass. Defer it. */
                        MB_STATS_INC(mb, callback_errors);
                        mb_log_callback_event(mb, MB_EVT_CALLBACK_SETTER_ERROR, fc, overlap_start, overlap_len);
                        have_setter_fail = 1u;
                        if (setter_fail_code == (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE && write_exception_code != 0u) {
                            setter_fail_code = write_exception_code;
                        }
                    }
                    if (rmw_result != 0 && rmw_result != -2) {
                        return MB_STATUS_SLAVE_DEVICE_FAILURE;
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

    /* ===== EXECUTION PHASE: Apply writes to storage ===== */
    curr = req_start;
    for (idx = first_relevant_idx;
         idx < tbl->count && curr <= req_end;
         idx++) {
        MbCoilItem item;
        uint16_t item_start;
        uint16_t item_len;
        uint16_t item_end;

        MB_TABLE_READ(item, (const MbCoilItem*)tbl->items, idx);
        item_start = MB_BIT_ITEM_ADDR(item);
        item_len = MB_BIT_ITEM_LEN(item);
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
            int write_status;
            uint8_t write_exception_code = 0u;
            (void)is_partial;

#if defined(MB_FEATURE_ACCESS_CONTROL)
            if (mb->write_access_level < mb_find_bit_access_range(access, overlap_start, overlap_len, 1u)) {
#if defined(MB_ACCESS_DENY_WRITE_IGNORE)
                curr = (uint32_t)overlap_end + 1u;
                continue;
#else
                return MB_ACCESS_DENY_WRITE_EXC_CODE;
#endif
            }
#endif
#if defined(MB_FEATURE_FULL_ACCESS_POLICY)
            if (is_partial && MB_BIT_ITEM_WRITE_FULL(item)) {
#if defined(MB_FULL_WRITE_SKIP_PARTIAL)
                curr = (uint32_t)overlap_end + 1u;
                continue;
#else
                return MB_STATUS_ILLEGAL_DATA_ADDRESS;
#endif
            }
#endif

            mb_accumulate_post_write_coil_range(mb, overlap_start, overlap_len);
            write_status = mb_write_bit_item_range(mb, &item, overlap_start, overlap_len, req_start, fc, &write_exception_code);
            if (write_status == -3) {
                return MB_STATUS_ILLEGAL_DATA_VALUE;
            }
            if (write_status == -2) {
                /* Address/access/policy checks already completed in the validation phase.
                 * Stop applying the request at the first execution failure so later
                 * descriptors cannot be modified after an exception is inevitable. */
                mb_log_callback_event(mb, MB_EVT_CALLBACK_SETTER_ERROR, fc, overlap_start, overlap_len);
                return write_exception_code ? write_exception_code : (uint8_t)MB_SETTER_VALIDATION_ERROR_CODE;
            }
            if (write_status != 0 && write_status != -2) {
                return MB_STATUS_SLAVE_DEVICE_FAILURE;
            }
            curr = (uint32_t)overlap_end + 1u;
        }
    }

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    if (mb->write_transaction_phase == 1u) {
#if defined(MB_FEATURE_BIT_CALLBACKS)
        if (needs_getter_pass &&
            mb_buffered_direct_bit_range(mb, tbl, access, first_relevant_idx, req_start, count, fc) != 0) {
            return MB_STATUS_SLAVE_DEVICE_FAILURE;
        }
#endif
        mb->write_transaction_phase = 2u;
        if (mb_buffered_direct_bit_range(mb,
                                         tbl,
                                         access,
                                         first_relevant_idx,
                                         req_start,
                                         count,
                                         fc) != 0) {
            return MB_STATUS_SLAVE_DEVICE_FAILURE;
        }
    }
#endif

    return MB_STATUS_OK;
}
#endif
