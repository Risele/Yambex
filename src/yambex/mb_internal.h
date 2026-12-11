#ifndef YAMBEX_MB_INTERNAL_H
#define YAMBEX_MB_INTERNAL_H

/*
 * Private declarations shared by Yambex implementation units.
 *
 * This header is not part of the public API and must not be included by
 * applications.
 */

#include "yambex.h"
#include <string.h>

#if defined(__GNUC__) || defined(__clang__)
#define MB_INTERNAL_NOINLINE __attribute__((noinline))
#define MB_INTERNAL_FORCEINLINE inline __attribute__((always_inline))
#define MB_INTERNAL_UNUSED __attribute__((unused))
#else
#define MB_INTERNAL_NOINLINE
#define MB_INTERNAL_FORCEINLINE inline
#define MB_INTERNAL_UNUSED
#endif

#if MB_MAP_HAS_HOLDING_VALIDATIONS
#define MB_MAP_HOLDING_VALIDATIONS_PTR(map) (&(map)->holding_reg_validations)
#else
#define MB_MAP_HOLDING_VALIDATIONS_PTR(map) NULL
#endif
#if MB_MAP_HAS_COIL_VALIDATIONS
#define MB_MAP_COIL_VALIDATIONS_PTR(map) (&(map)->coil_validations)
#else
#define MB_MAP_COIL_VALIDATIONS_PTR(map) NULL
#endif
#if MB_MAP_HAS_COIL_ACCESS
#define MB_MAP_COIL_ACCESS_PTR(map) (&(map)->coil_access)
#else
#define MB_MAP_COIL_ACCESS_PTR(map) NULL
#endif
#if MB_MAP_HAS_DISCRETE_INPUT_ACCESS
#define MB_MAP_DISCRETE_INPUT_ACCESS_PTR(map) (&(map)->discrete_input_access)
#else
#define MB_MAP_DISCRETE_INPUT_ACCESS_PTR(map) NULL
#endif
#if MB_MAP_HAS_HOLDING_ACCESS
#define MB_MAP_HOLDING_ACCESS_PTR(map) (&(map)->holding_reg_access)
#else
#define MB_MAP_HOLDING_ACCESS_PTR(map) NULL
#endif
#if MB_MAP_HAS_INPUT_ACCESS
#define MB_MAP_INPUT_ACCESS_PTR(map) (&(map)->input_reg_access)
#else
#define MB_MAP_INPUT_ACCESS_PTR(map) NULL
#endif

#if !defined(MB_DISABLE_HOLDING_REGS) || !defined(MB_DISABLE_INPUT_REGS)
#define MB_HAVE_REG_READ_CATEGORIES 1
#else
#define MB_HAVE_REG_READ_CATEGORIES 0
#endif

#if !defined(MB_DISABLE_COILS) || !defined(MB_DISABLE_DISCRETE_INPUTS)
#define MB_HAVE_BIT_READ_CATEGORIES 1
#else
#define MB_HAVE_BIT_READ_CATEGORIES 0
#endif

#if !defined(MB_DISABLE_HOLDING_REGS)
#define MB_HAVE_REG_WRITE_CATEGORIES 1
#else
#define MB_HAVE_REG_WRITE_CATEGORIES 0
#endif

#if !defined(MB_DISABLE_COILS)
#define MB_HAVE_BIT_WRITE_CATEGORIES 1
#else
#define MB_HAVE_BIT_WRITE_CATEGORIES 0
#endif

#if MB_HAVE_REG_READ_CATEGORIES || MB_HAVE_BIT_READ_CATEGORIES
#define MB_HAVE_READ_CATEGORIES 1
#else
#define MB_HAVE_READ_CATEGORIES 0
#endif

#if MB_HAVE_REG_WRITE_CATEGORIES || MB_HAVE_BIT_WRITE_CATEGORIES
#define MB_HAVE_WRITE_CATEGORIES 1
#else
#define MB_HAVE_WRITE_CATEGORIES 0
#endif

#if defined(MB_FEATURE_STATS)
#define MB_STATS_INC(mb_ptr, field) do { (mb_ptr)->stats.field++; } while (0)
#else
#define MB_STATS_INC(mb_ptr, field) do { (void)(mb_ptr); } while (0)
#endif

static MB_INTERNAL_FORCEINLINE uint8_t mb_u16_add_with_limit(uint16_t a,
                                                             uint16_t b,
                                                             uint16_t limit,
                                                             uint16_t* sum)
{
    if (a > limit || b > (uint16_t)(limit - a)) {
        return 0u;
    }
    if (sum) {
        *sum = (uint16_t)(a + b);
    }
    return 1u;
}

static MB_INTERNAL_FORCEINLINE uint8_t mb_u16_range_end(uint16_t first,
                                                        uint16_t count,
                                                        uint16_t* end)
{
    uint16_t delta;

    if (count == 0u) {
        return 0u;
    }
    delta = (uint16_t)(count - 1u);
    return mb_u16_add_with_limit(first, delta, UINT16_MAX, end);
}

static inline int mb_req_read_span(MbBase* mb,
                                   uint16_t offset,
                                   uint8_t* dst,
                                   uint16_t len)
{
    if (!mb || (!dst && len != 0u)) {
        return -1;
    }
    if (len == 0u) {
        return 0;
    }

    if (offset > mb->request_buffer_length ||
        len > (uint16_t)(mb->request_buffer_length - offset)) {
        return -1;
    }

#if !defined(MB_FEATURE_FRAME_READER)
    if (!mb->request_buffer) {
        return -1;
    }
    memcpy(dst, &mb->request_buffer[offset], len);
    return 0;
#else
    if (mb->request_reader) {
        if (mb->request_reader(offset, dst, len, mb->request_reader_ctx) == 0) {
            return 0;
        }
        mb->request_reader_failed = 1u;
        return -1;
    }

    if (!mb->request_buffer) {
        return -1;
    }
    memcpy(dst, &mb->request_buffer[offset], len);
    return 0;
#endif
}

static inline uint8_t mb_req_read_u8(MbBase* mb, uint16_t offset, int* ok)
{
    uint8_t value = 0u;

    if (ok) {
        *ok = 0;
    }

#if !defined(MB_FEATURE_FRAME_READER)
    if (!mb || !mb->request_buffer || offset >= mb->request_buffer_length) {
        return 0u;
    }
    value = mb->request_buffer[offset];
#else
    if (mb && !mb->request_reader) {
        if (!mb->request_buffer || offset >= mb->request_buffer_length) {
            return 0u;
        }
        value = mb->request_buffer[offset];
    } else if (mb_req_read_span(mb, offset, &value, 1u) != 0) {
        return 0u;
    }
#endif

    if (ok) {
        *ok = 1;
    }
    return value;
}

static inline uint16_t mb_req_read_u16(MbBase* mb, uint16_t offset, int* ok)
{
    uint8_t bytes[2] = { 0u, 0u };
    if (ok) {
        *ok = 0;
    }

#if !defined(MB_FEATURE_FRAME_READER)
    if (!mb || !mb->request_buffer || offset > mb->request_buffer_length ||
        (uint16_t)(mb->request_buffer_length - offset) < 2u) {
        return 0u;
    }
    bytes[0] = mb->request_buffer[offset];
    bytes[1] = mb->request_buffer[(uint16_t)(offset + 1u)];
#else
    if (mb && !mb->request_reader) {
        if (!mb->request_buffer || offset > mb->request_buffer_length ||
            (uint16_t)(mb->request_buffer_length - offset) < 2u) {
            return 0u;
        }
        bytes[0] = mb->request_buffer[offset];
        bytes[1] = mb->request_buffer[(uint16_t)(offset + 1u)];
    } else if (mb_req_read_span(mb, offset, bytes, 2u) != 0) {
        return 0u;
    }
#endif

    if (ok) {
        *ok = 1;
    }
    return (uint16_t)(((uint16_t)bytes[0] << 8) | (uint16_t)bytes[1]);
}

#ifdef __cplusplus
extern "C" {
#endif

uint8_t mb_address_matches(const MbBase* mb,
                           uint8_t address,
                           uint8_t allow_broadcast);
uint8_t mb_is_supported_function_code(const MbBase* mb, uint8_t fc);
#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
uint8_t mb_is_builtin_function_code(uint8_t fc);
int8_t mb_find_custom_function(const MbBase* mb,
                               uint8_t fc,
                               MbCustomFunctionItem* item);
#endif
#if MB_RUNTIME_REG_VALUE_VALIDATION || MB_RUNTIME_COIL_VALUE_VALIDATION || (MB_HAVE_REG_WRITE_CATEGORIES && MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
uint16_t mb_validation_start(const void* items, uint16_t count, size_t stride,
                             uint16_t max_span, uint16_t addr, uint16_t* cursor);
#endif
uint16_t mb_find_first_range_rule(const void* items,
                                  uint16_t item_count,
                                  uint16_t item_size,
                                  uint16_t req_start);
#if MB_HAVE_READ_CATEGORIES || MB_HAVE_WRITE_CATEGORIES
uint16_t mb_find_first_descriptor(const MbTableInfo* tbl,
                                  uint16_t req_start,
                                  uint16_t descriptor_size);
int mb_outer_range_violation(const MbTableInfo* tbl,
                             uint16_t addr,
                             uint16_t count);
#endif
#if MB_HAVE_REG_WRITE_CATEGORIES || MB_HAVE_BIT_WRITE_CATEGORIES
uint8_t mb_map_setter_error_to_exception(int setter_result);
#endif
#if MB_HAVE_REG_WRITE_CATEGORIES
uint16_t mb_get_req_reg_word(MbBase* mb,
                             uint8_t fc,
                             uint16_t index,
                             int* ok);
uint8_t mb_table_write_regs(MbBase* mb,
                            const MbTableInfo* tbl,
                            const MbRegValidationTableInfo* validations,
                            const MbRegAccessTableInfo* access,
                            uint8_t fc,
                            uint16_t start_addr,
                            uint16_t count);
#endif
#if MB_HAVE_REG_READ_CATEGORIES
uint8_t mb_table_read_regs(MbBase* mb,
                           const MbTableInfo* tbl,
                           const MbRegAccessTableInfo* access,
                           uint8_t fc,
                           uint16_t start_addr,
                           uint16_t count,
                           uint8_t is_input_table);
#endif
#if defined(MB_FEATURE_ACCESS_TIMEOUT)
void mb_refresh_read_access_timeout(MbBase* mb);
void mb_refresh_write_access_timeout(MbBase* mb);
#endif
#if MB_HAVE_BIT_WRITE_CATEGORIES
uint8_t mb_get_req_coil_bit(MbBase* mb,
                            uint8_t fc,
                            uint16_t index,
                            int* ok);
uint8_t mb_table_write_bits(MbBase* mb,
                            const MbTableInfo* tbl,
                            const MbBitAccessTableInfo* access,
                            const MbCoilValidationTableInfo* validations,
                            uint8_t fc,
                            uint16_t start_addr,
                            uint16_t count);
#endif
#if MB_HAVE_BIT_READ_CATEGORIES
uint8_t mb_table_read_bits(MbBase* mb,
                           const MbTableInfo* tbl,
                           const MbBitAccessTableInfo* access,
                           uint8_t fc,
                           uint16_t start_addr,
                           uint16_t count,
                           uint8_t is_discrete_input_table);
#endif
int8_t mb_build_rtu_response(MbBase* mb);
#if defined(MB_ENABLE_TCP)
int8_t mb_build_tcp_response(MbBase* mb);
#endif

#ifdef __cplusplus
}
#endif

#endif /* YAMBEX_MB_INTERNAL_H */
