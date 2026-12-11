/*
 * Table-map primitives shared by register and bit pipelines.
 */

#include "yambex.h"
#include "yambex/mb_internal.h"
#include "yambex/mb_log.h"
#include <assert.h>

#if !defined(MB_STATIC_MAP_ONLY)

#ifndef NDEBUG
static void mb_map_assert_condition(int condition)
{
    assert(condition);
}
#define MB_MAP_ASSERT(condition) mb_map_assert_condition(!!(condition))
#else
#define MB_MAP_ASSERT(condition) ((void)0)
#endif

#if MB_LOG_COMPILE_ERROR || MB_LOG_COMPILE_INFO
static uint8_t mb_map_is_tcp_mode(const MbBase* mb)
{
#if !defined(MB_ENABLE_TCP)
    (void)mb;
    return 0u;
#else
    return (mb && mb->protocol_mode == MB_MODE_TCP) ? 1u : 0u;
#endif
}

static void mb_map_log_event(MbBase* mb,
                             MB_LogEventId id,
                             unsigned level,
                             uint32_t detail0,
                             uint32_t detail1)
{
    uint8_t slave_or_unit = 0u;

    if (mb) {
#if defined(MB_ENABLE_TCP)
        if (mb_map_is_tcp_mode(mb)) {
            slave_or_unit = mb->tcp_unit_id;
        } else
#endif
        {
            slave_or_unit = mb->slave_address;
        }
    }

    MB_LOG_EVT(level,
               id,
               mb_map_is_tcp_mode(mb) ? MB_MODE_TCP : MB_MODE_RTU,
               MB_LOG_DIR_INTERNAL,
               slave_or_unit,
               0u,
               0u,
               0u,
               NULL,
               0u,
               detail0,
               detail1);
}
#else
#define mb_map_log_event(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#if !defined(MB_DISABLE_TABLE_VALIDATION)
#if (!defined(MB_DISABLE_HOLDING_REGS) || !defined(MB_DISABLE_INPUT_REGS))
static uint16_t mb_reg_scalar_words(MbDataType type)
{
    return mbDataTypeDefaultWordCount(type);
}
#endif


#if (!defined(MB_DISABLE_HOLDING_REGS) || !defined(MB_DISABLE_INPUT_REGS))
static uint8_t mb_reg_is_scalar_sequence(MbDataType type, uint16_t word_count)
{
    uint16_t scalar_words = mb_reg_scalar_words(type);

    if (scalar_words == 0u || word_count == 0u) {
        return 0u;
    }
    return (uint8_t)((word_count % scalar_words) == 0u ? 1u : 0u);
}
#endif

#endif

/**
 * @brief Returns maximum of two uint16 values.
 *
 * INITIALIZATION
 * @param a First operand.
 * @param b Second operand.
 * @return maximum of two uint16 values.
 */
#if !defined(MB_DISABLE_TABLE_VALIDATION)
#if !defined(MB_DISABLE_INPUT_REGS)
static uint16_t mb_max_u16(uint16_t a, uint16_t b)
{
    return (a > b) ? a : b;
}
#endif

#endif

#if !defined(MB_DISABLE_TABLE_VALIDATION)
#if (!defined(MB_DISABLE_HOLDING_REGS) || !defined(MB_DISABLE_INPUT_REGS))
static uint16_t mb_reg_stage_words(MbDataType type, uint16_t word_count)
{
    uint16_t scalar_words = mb_reg_scalar_words(type);

    if (mb_reg_is_scalar_sequence(type, word_count)) {
        return scalar_words;
    }
    return word_count;
}
#endif


#if (!defined(MB_DISABLE_HOLDING_REGS) || !defined(MB_DISABLE_INPUT_REGS))
static uint16_t mb_reg_stage_bytes(MbDataType type, uint16_t word_count)
{
    uint16_t stage_words = mb_reg_stage_words(type, word_count);

    return (uint16_t)(stage_words * 2u);
}
#endif

#endif

#if !defined(MB_DISABLE_TABLE_VALIDATION)

/**
 * @brief Computes largest native byte footprint among register items in table.
 * @param items Pointer to table items array.
 * @return Maximum item payload size in bytes across table entries.
 */
#if !defined(MB_DISABLE_HOLDING_REGS)
static uint16_t mb_holding_reg_table_max_item_bytes(const MbHoldingRegItem* items,
                                                    uint16_t count)
{
    uint16_t max_bytes = 0u;
    uint16_t i;
    MbHoldingRegItem item;

    if (!items) {
        return 0u;
    }

    for (i = 0u; i < count; i++) {
        uint16_t item_bytes;

        MB_TABLE_READ(item, items, i);
        item_bytes = mb_reg_stage_bytes(MB_ITEM_TYPE(item), MB_ITEM_LEN(item));
        if (item_bytes > max_bytes) {
            max_bytes = item_bytes;
        }
    }

    return max_bytes;
}
#endif

#if !defined(MB_DISABLE_INPUT_REGS)
static uint16_t mb_input_reg_table_max_item_bytes(const MbInputRegItem* items,
                                                  uint16_t count)
{
    uint16_t max_bytes = 0u;
    uint16_t i;
    MbInputRegItem item;

    if (!items) {
        return 0u;
    }

    for (i = 0u; i < count; i++) {
        uint16_t item_bytes;

        MB_TABLE_READ(item, items, i);
        item_bytes = mb_reg_stage_bytes(MB_IREG_ITEM_TYPE(item), MB_IREG_ITEM_LEN(item));
        if (item_bytes > max_bytes) {
            max_bytes = item_bytes;
        }
    }

    return max_bytes;
}
#endif

/**
 * @brief Calculates required staging-buffer size from all register tables in map.
 * @param map Pointer to register map definition.
 * @return Required staging buffer size in bytes for the provided map.
 */
static uint16_t mb_required_stage_bytes_from_map(const MbTableMap* map)
{
    uint16_t reg_stage_bytes = 0u;

    if (!map) {
        return 0u;
    }

#if !defined(MB_DISABLE_HOLDING_REGS)
    reg_stage_bytes = mb_holding_reg_table_max_item_bytes(
        (const MbHoldingRegItem*)map->holding_regs.items,
        map->holding_regs.count);
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
    reg_stage_bytes = mb_max_u16(
        reg_stage_bytes,
        mb_input_reg_table_max_item_bytes((const MbInputRegItem*)map->input_regs.items,
                                          map->input_regs.count));
#endif
    return reg_stage_bytes;
}
#else
static uint16_t mb_required_stage_bytes_from_map(const MbTableMap* map)
{
    (void)map;
    return 0u;
}
#endif

/**
 * @brief Validates register table ordering and overlap constraints.
 *
 * mb_validate_reg_table_sorted - Validate register table is sorted by address.
 * 
 * Registers must be in ascending order by address for efficient lookup.
 * RETURN: 0 if sorted, -1 if unsorted
 * @param items Pointer to table items array.
 * @return 0 if sorted, -1 if unsorted.
 */
#if !defined(MB_DISABLE_HOLDING_REGS)
static int8_t mb_validate_holding_reg_table_sorted(const MbHoldingRegItem* items, uint16_t reg_count)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)reg_count;
    return 0;
#else
    uint16_t prev_end = 0u;
    uint16_t i;
    MbHoldingRegItem item;

    if (!items) {
        return 0;
    }

    for (i = 0u; i < reg_count; i++) {
        uint16_t addr;
        uint16_t len;
        uint16_t end;

        MB_TABLE_READ(item, items, i);
        if (MB_ITEM_LEN(item) == 0u) {
            return -1;
        }

        addr = MB_ITEM_ADDR(item);
        len = MB_ITEM_LEN(item);
        if (!mb_u16_range_end(addr, len, &end)) {
            MB_MAP_ASSERT(0); /* Register table entry exceeds 16-bit address space */
            mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 1u, (uint32_t)i);
            return -1;
        }

        if (!MB_ITEM_VALUE_PTR(item)
#if defined(MB_FEATURE_REG_CALLBACKS)
            && !MB_ITEM_GETTER(item) && !MB_ITEM_SETTER(item)
#endif
        ) {
            return -1;
        }

        if (i > 0u) {
            MB_MAP_ASSERT(addr > prev_end);
            if (addr <= prev_end) {
                mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 2u, (uint32_t)i);
                return -1;
            }
        }

        prev_end = end;
    }
    return 0;
#endif
}
#endif


#if !defined(MB_DISABLE_INPUT_REGS)
static int8_t mb_validate_input_reg_table_sorted(const MbInputRegItem* items, uint16_t reg_count)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)reg_count;
    return 0;
#else
    uint16_t prev_end = 0u;
    uint16_t i;
    MbInputRegItem item;

    if (!items) {
        return 0;
    }

    for (i = 0u; i < reg_count; i++) {
        uint16_t addr;
        uint16_t len;
        uint16_t end;

        MB_TABLE_READ(item, items, i);
        if (MB_IREG_ITEM_LEN(item) == 0u) {
            return -1;
        }

        addr = MB_IREG_ITEM_ADDR(item);
        len = MB_IREG_ITEM_LEN(item);
        if (!mb_u16_range_end(addr, len, &end)) {
            MB_MAP_ASSERT(0); /* Input register table entry exceeds 16-bit address space */
            mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 1u, (uint32_t)i);
            return -1;
        }

        if (!MB_IREG_ITEM_VALUE_PTR(item)
#if defined(MB_FEATURE_REG_CALLBACKS)
            && !MB_IREG_ITEM_GETTER(item)
#endif
        ) {
            return -1;
        }

        if (i > 0u) {
            MB_MAP_ASSERT(addr > prev_end);
            if (addr <= prev_end) {
                mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 2u, (uint32_t)i);
                return -1;
            }
        }

        prev_end = end;
    }
    return 0;
#endif
}
#endif


/**
 * @brief Validates bit table ordering and overlap constraints.
 *
 * mb_validate_bit_table_sorted - Validate bit table is sorted by address.
 * 
 * Bits must be in ascending order by address for efficient lookup.
 * RETURN: 0 if sorted, -1 if unsorted
 * @param items Pointer to table items array.
 * @return 0 if sorted, -1 if unsorted.
 */
#if !defined(MB_DISABLE_COILS)
static int8_t mb_validate_bit_table_sorted(const MbCoilItem* items, uint16_t reg_count)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)reg_count;
    return 0;
#else
    uint16_t prev_end = 0u;
    uint16_t i;
    MbCoilItem item;
    
    
    if (!items) {
        return 0;
    }

    for (i = 0u; i < reg_count; i++) {
        uint16_t addr;
        uint16_t len;
        uint16_t end;

        MB_TABLE_READ(item, items, i);
        if (MB_COIL_ITEM_LEN(item) == 0u) {
            return -1;
        }
        if (!MB_BIT_TYPE_IS_ENABLED(MB_COIL_ITEM_TYPE(item))) {
            return -1;
        }

        addr = MB_COIL_ITEM_ADDR(item);
        len = MB_COIL_ITEM_LEN(item);
        if (!mb_u16_range_end(addr, len, &end)) {
            MB_MAP_ASSERT(0); /* Bit table entry exceeds 16-bit address space */
            mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 3u, (uint32_t)i);
            return -1;
        }

        if (!MB_COIL_ITEM_VALUE_PTR(item)
#if defined(MB_FEATURE_BIT_CALLBACKS)
            && !MB_COIL_ITEM_GETTER(item) && !MB_COIL_ITEM_SETTER(item)
#endif
        ) {
            return -1;
        }

        if (i > 0u) {
            MB_MAP_ASSERT(addr > prev_end);
            if (addr <= prev_end) {
                mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 4u, (uint32_t)i);
                return -1;
            }
        }

        prev_end = end;
    }
    return 0;
#endif
}
#endif


#if !defined(MB_DISABLE_DISCRETE_INPUTS)
static int8_t mb_validate_discrete_input_table_sorted(const MbDiscreteInputItem* items, uint16_t reg_count)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)reg_count;
    return 0;
#else
    uint16_t prev_end = 0u;
    uint16_t i;
    MbDiscreteInputItem item;

    if (!items) {
        return 0;
    }

    for (i = 0u; i < reg_count; i++) {
        uint16_t addr;
        uint16_t len;
        uint16_t end;

        MB_TABLE_READ(item, items, i);
        if (MB_DI_ITEM_LEN(item) == 0u) {
            return -1;
        }
        if (!MB_BIT_TYPE_IS_ENABLED(MB_DI_ITEM_TYPE(item))) {
            return -1;
        }

        addr = MB_DI_ITEM_ADDR(item);
        len = MB_DI_ITEM_LEN(item);
        if (!mb_u16_range_end(addr, len, &end)) {
            MB_MAP_ASSERT(0); /* Discrete input table entry exceeds 16-bit address space */
            mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 3u, (uint32_t)i);
            return -1;
        }

        if (!MB_DI_ITEM_VALUE_PTR(item)
#if defined(MB_FEATURE_BIT_CALLBACKS)
            && !MB_DI_ITEM_GETTER(item)
#endif
        ) {
            return -1;
        }

        if (i > 0u) {
            MB_MAP_ASSERT(addr > prev_end);
            if (addr <= prev_end) {
                mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 4u, (uint32_t)i);
                return -1;
            }
        }

        prev_end = end;
    }
    return 0;
#endif
}
#endif


#if !defined(MB_DISABLE_TABLE_VALIDATION) && !defined(MB_DISABLE_VALUE_VALIDATION)
#if MB_MAP_HAS_HOLDING_VALIDATIONS
static int8_t mb_reg_validation_span_is_valid(const MbTableInfo* table,
                                              uint16_t first_addr,
                                              uint16_t reg_count)
{
    uint16_t curr;
    uint16_t end;
    uint16_t i;

    if (!table || !table->items || reg_count == 0u) {
        return -1;
    }
    if (!mb_u16_range_end(first_addr, reg_count, &end)) {
        return -1;
    }

    curr = first_addr;

    for (i = 0u; i < table->count && curr <= end; i++) {
        MbHoldingRegItem item;
        uint16_t item_start;
        uint16_t item_len;
        uint16_t item_end;
        uint16_t overlap_start;
        uint16_t overlap_end;
        uint16_t unit_words;

        MB_TABLE_READ(item, (const MbHoldingRegItem*)table->items, i);
        item_start = MB_ITEM_ADDR(item);
        item_len = MB_ITEM_LEN(item);
        if (item_len == 0u) {
            break;
        }
        item_end = (uint16_t)(item_start + item_len - 1u);
        if (item_end < curr) {
            continue;
        }
        if (item_start > curr) {
            return -1;
        }

        overlap_start = curr;
        overlap_end = (item_end < end) ? item_end : end;
        unit_words = mb_reg_scalar_words(MB_ITEM_TYPE(item));
        if (unit_words > 0u) {
            if (((overlap_start - item_start) % unit_words) != 0u ||
                (((overlap_end - item_start + 1u) % unit_words) != 0u)) {
                return -1;
            }
        } else if (overlap_start != item_start || overlap_end != item_end) {
            return -1;
        }

        if (item_end >= end) {
            return 0;
        }
        curr = (uint16_t)(item_end + 1u);
    }

    return -1;
}
#endif

#endif

#if MB_MAP_HAS_HOLDING_VALIDATIONS
static int8_t mb_validate_reg_validation_rules(const MbRegValidationRule* items,
                                               uint16_t rule_count,
                                               const MbTableInfo* reg_table)
{
#if defined(MB_DISABLE_VALUE_VALIDATION)
    (void)reg_table;
    return (items || rule_count != 0u) ? -1 : 0;
#elif defined(MB_DISABLE_TABLE_VALIDATION) && \
      MB_RUNTIME_REG_VALIDATION_RANGE && MB_RUNTIME_REG_VALIDATION_LIST && \
      MB_RUNTIME_REG_VALIDATION_MASK && MB_RUNTIME_REG_VALIDATION_USER
    (void)items;
    (void)rule_count;
    (void)reg_table;
    return 0;
#else
    uint16_t i;
    uint16_t prev_first = 0u;

#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)reg_table;
#endif

    if (!items) {
        return (rule_count == 0u) ? 0 : -1;
    }

    for (i = 0u; i < rule_count; i++) {
        MbRegValidationRule rule;
        uint16_t first;
        uint16_t end;
        uint8_t kind;

        MB_TABLE_READ(rule, items, i);
        if (rule.reg_count == 0u) {
            return -1;
        }

        first = rule.first_addr;
        if (!mb_u16_range_end(first, rule.reg_count, &end)) {
            return -1;
        }

        if (i > 0u && first < prev_first) {
            return -1;
        }
        prev_first = first;

        kind = MB_VALIDATION_KIND(rule.validation);
        if (kind == MB_CHECK_NONE || kind > MB_CHECK_USER) {
            return -1;
        }
#if !MB_RUNTIME_REG_VALIDATION_RANGE
        if (kind == MB_CHECK_RANGE) {
            return -1;
        }
#endif
#if !MB_RUNTIME_REG_VALIDATION_LIST
        if (kind == MB_CHECK_LIST) {
            return -1;
        }
#endif
#if !MB_RUNTIME_REG_VALIDATION_MASK
        if (kind == MB_CHECK_MASK) {
            return -1;
        }
#endif
#if !MB_RUNTIME_REG_VALIDATION_USER
        if (kind == MB_CHECK_USER) {
            return -1;
        }
#endif
#if defined(MB_DISABLE_TABLE_VALIDATION)
        continue;
#else
        if (kind == MB_CHECK_USER && !rule.validation.payload.value_validator) {
            return -1;
        }

        if (mb_reg_validation_span_is_valid(reg_table,
                                            first,
                                            rule.reg_count) != 0) {
            return -1;
        }
#endif
    }

    return 0;
#endif
}
#endif


#if !defined(MB_DISABLE_TABLE_VALIDATION)
#if (MB_MAP_HAS_HOLDING_ACCESS || MB_MAP_HAS_INPUT_ACCESS || ((!defined(MB_DISABLE_HOLDING_REGS)) && (defined(MB_FEATURE_POST_WRITE_HOOKS) || defined(MB_FEATURE_BROADCAST_RANGES))))
static int8_t mb_reg_access_span_is_covered(const MbTableInfo* table,
                                            uint8_t is_input_table,
                                            uint16_t first_addr,
                                            uint16_t reg_count)
{
    uint16_t curr;
    uint16_t end;
    uint16_t i;

    if (!table || !table->items || reg_count == 0u) {
        return -1;
    }

    if (!mb_u16_range_end(first_addr, reg_count, &end)) {
        return -1;
    }

    curr = first_addr;

    for (i = 0u; i < table->count && curr <= end; i++) {
        uint16_t item_start;
        uint16_t item_len;
        uint16_t item_end;

        if (is_input_table) {
            MbInputRegItem item;
            MB_TABLE_READ(item, (const MbInputRegItem*)table->items, i);
            item_start = MB_IREG_ITEM_ADDR(item);
            item_len = MB_IREG_ITEM_LEN(item);
        } else {
            MbHoldingRegItem item;
            MB_TABLE_READ(item, (const MbHoldingRegItem*)table->items, i);
            item_start = MB_ITEM_ADDR(item);
            item_len = MB_ITEM_LEN(item);
        }

        if (item_len == 0u) {
            break;
        }
        item_end = (uint16_t)(item_start + item_len - 1u);
        if (item_end < curr) {
            continue;
        }
        if (item_start > curr) {
            return -1;
        }
        if (item_end >= end) {
            return 0;
        }
        curr = (uint16_t)(item_end + 1u);
    }

    return -1;
}
#endif

#endif

#if MB_MAP_HAS_HOLDING_ACCESS || MB_MAP_HAS_INPUT_ACCESS
static int8_t mb_validate_reg_access_rules(const MbRegAccessRule* items,
                                           uint16_t rule_count,
                                           const MbTableInfo* reg_table,
                                           uint8_t is_input_table)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)rule_count;
    (void)reg_table;
    (void)is_input_table;
    return 0;
#else
    uint16_t i;
    uint16_t prev_end = 0u;

    if (!items) {
        return (rule_count == 0u) ? 0 : -1;
    }

    for (i = 0u; i < rule_count; i++) {
        MbRegAccessRule rule;
        uint16_t first;
        uint16_t end;

        MB_TABLE_READ(rule, items, i);
        if (rule.reg_count == 0u) {
            return -1;
        }

        first = rule.first_addr;
        if (!mb_u16_range_end(first, rule.reg_count, &end)) {
            return -1;
        }

        if (i > 0u && first <= prev_end) {
            return -1;
        }
        prev_end = end;

        if (mb_reg_access_span_is_covered(reg_table,
                                          is_input_table,
                                          first,
                                          rule.reg_count) != 0) {
            return -1;
        }

        if (!MB_ACCESS_READ_LEVEL_IS_VALID(MB_REG_ACCESS_READ(rule.access)) ||
            !MB_ACCESS_WRITE_LEVEL_IS_VALID(MB_REG_ACCESS_WRITE(rule.access))) {
            return -1;
        }
    }

    return 0;
#endif
}
#endif


#if !defined(MB_DISABLE_TABLE_VALIDATION)
#if (MB_MAP_HAS_COIL_ACCESS || MB_MAP_HAS_DISCRETE_INPUT_ACCESS || MB_MAP_HAS_COIL_VALIDATIONS || ((!defined(MB_DISABLE_COILS)) && (defined(MB_FEATURE_POST_WRITE_HOOKS) || defined(MB_FEATURE_BROADCAST_RANGES))))
static int8_t mb_bit_access_span_is_covered(const MbTableInfo* table,
                                            uint8_t is_discrete_input_table,
                                            uint16_t first_addr,
                                            uint16_t bit_count)
{
    uint16_t curr;
    uint16_t end;
    uint16_t i;

    if (!table || !table->items || bit_count == 0u) {
        return -1;
    }

    if (!mb_u16_range_end(first_addr, bit_count, &end)) {
        return -1;
    }

    curr = first_addr;

    for (i = 0u; i < table->count && curr <= end; i++) {
        uint16_t item_start;
        uint16_t item_len;
        uint16_t item_end;

        if (is_discrete_input_table) {
            MbDiscreteInputItem item;
            MB_TABLE_READ(item, (const MbDiscreteInputItem*)table->items, i);
            item_start = MB_DI_ITEM_ADDR(item);
            item_len = MB_DI_ITEM_LEN(item);
        } else {
            MbCoilItem item;
            MB_TABLE_READ(item, (const MbCoilItem*)table->items, i);
            item_start = MB_BIT_ITEM_ADDR(item);
            item_len = MB_BIT_ITEM_LEN(item);
        }

        if (item_len == 0u) {
            break;
        }
        item_end = (uint16_t)(item_start + item_len - 1u);
        if (item_end < curr) {
            continue;
        }
        if (item_start > curr) {
            return -1;
        }
        if (item_end >= end) {
            return 0;
        }
        curr = (uint16_t)(item_end + 1u);
    }

    return -1;
}
#endif

#endif

#if MB_MAP_HAS_COIL_ACCESS || MB_MAP_HAS_DISCRETE_INPUT_ACCESS
static int8_t mb_validate_bit_access_rules(const MbBitAccessRule* items,
                                           uint16_t rule_count,
                                           const MbTableInfo* bit_table,
                                           uint8_t is_discrete_input_table)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)rule_count;
    (void)bit_table;
    (void)is_discrete_input_table;
    return 0;
#else
    uint16_t i;
    uint16_t prev_end = 0u;

    if (!items) {
        return (rule_count == 0u) ? 0 : -1;
    }

    for (i = 0u; i < rule_count; i++) {
        MbBitAccessRule rule;
        uint16_t first;
        uint16_t end;

        MB_TABLE_READ(rule, items, i);
        if (rule.bit_count == 0u) {
            return -1;
        }

        first = rule.first_addr;
        if (!mb_u16_range_end(first, rule.bit_count, &end)) {
            return -1;
        }

        if (i > 0u && first <= prev_end) {
            return -1;
        }
        prev_end = end;

        if (mb_bit_access_span_is_covered(bit_table,
                                          is_discrete_input_table,
                                          first,
                                          rule.bit_count) != 0) {
            return -1;
        }

        if (!MB_ACCESS_READ_LEVEL_IS_VALID(MB_BIT_ACCESS_READ(rule.access)) ||
            !MB_ACCESS_WRITE_LEVEL_IS_VALID(MB_BIT_ACCESS_WRITE(rule.access))) {
            return -1;
        }
    }

    return 0;
#endif
}
#endif


#if MB_MAP_HAS_COIL_VALIDATIONS
static int8_t mb_validate_coil_validation_rules(const MbCoilValidationRule* items,
                                                uint16_t rule_count,
                                                const MbTableInfo* coil_table)
{
#if defined(MB_DISABLE_VALUE_VALIDATION)
    (void)coil_table;
    return (items || rule_count != 0u) ? -1 : 0;
#elif defined(MB_DISABLE_TABLE_VALIDATION) && \
      MB_RUNTIME_COIL_VALIDATION_VALUE && MB_RUNTIME_COIL_VALIDATION_USER && \
      MB_RUNTIME_COIL_VALIDATION_MASK
    (void)items;
    (void)rule_count;
    (void)coil_table;
    return 0;
#else
    uint16_t i;
    uint16_t prev_first = 0u;

#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)coil_table;
#endif

    if (!items) {
        return (rule_count == 0u) ? 0 : -1;
    }

    for (i = 0u; i < rule_count; i++) {
        MbCoilValidationRule rule;
        uint16_t first;
        uint16_t end;

        MB_TABLE_READ(rule, items, i);
        if (rule.bit_count == 0u) {
            return -1;
        }
        if (rule.kind == (uint8_t)MB_COIL_VALIDATION_VALUE) {
#if !MB_RUNTIME_COIL_VALIDATION_VALUE
            return -1;
#endif
            if (!rule.validate.value) {
                return -1;
            }
        } else if (rule.kind == (uint8_t)MB_COIL_VALIDATION_USER) {
#if !MB_RUNTIME_COIL_VALIDATION_USER
            return -1;
#endif
            if (!rule.validate.user) {
                return -1;
            }
        } else if (rule.kind == (uint8_t)MB_COIL_VALIDATION_MASK) {
#if !MB_RUNTIME_COIL_VALIDATION_MASK
            return -1;
#endif
            if (rule.bit_count > 64u) {
                return -1;
            }
        } else {
            return -1;
        }

        first = rule.first_addr;
        if (!mb_u16_range_end(first, rule.bit_count, &end)) {
            return -1;
        }

        if (i > 0u && first < prev_first) {
            return -1;
        }
        prev_first = first;

#if defined(MB_DISABLE_TABLE_VALIDATION)
        continue;
#else
        if (mb_bit_access_span_is_covered(coil_table,
                                          0u,
                                          first,
                                          rule.bit_count) != 0) {
            return -1;
        }
#endif
    }

    return 0;
#endif
}
#endif


#if defined(MB_FEATURE_POST_WRITE_HOOKS)
#define MB_POST_VALIDATE_OK              0
#define MB_POST_VALIDATE_HANDLER_COUNT   1
#define MB_POST_VALIDATE_NULL_HANDLER    2
#define MB_POST_VALIDATE_EMPTY_RANGE     3
#define MB_POST_VALIDATE_ADDR_OVERFLOW   4
#define MB_POST_VALIDATE_OVERLAP         5
#define MB_POST_VALIDATE_RANGE_UNCOVERED 6
#define MB_POST_VALIDATE_MASK            7

#if !defined(MB_DISABLE_TABLE_VALIDATION)
#if (!defined(MB_DISABLE_HOLDING_REGS) || !defined(MB_DISABLE_COILS))
static mb_post_mask_t mb_post_declared_mask(uint16_t handler_count)
{
    uint16_t count = handler_count;

    if (count > (uint16_t)MB_POST_HANDLERS_MAX) {
        count = (uint16_t)MB_POST_HANDLERS_MAX;
    }
    if (count == 0u) {
        return (mb_post_mask_t)0u;
    }
    if (count >= 64u) {
        return (mb_post_mask_t)UINT64_MAX;
    }
    return (mb_post_mask_t)(((uint64_t)1u << count) - 1u);
}
#endif

#endif

static int8_t mb_validate_post_write_handlers(const MbPostWriteHandlerItem* items,
                                              uint16_t handler_count)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)handler_count;
    return MB_POST_VALIDATE_OK;
#else
    uint16_t i;

    if (!items) {
        return (handler_count == 0u) ? MB_POST_VALIDATE_OK : MB_POST_VALIDATE_HANDLER_COUNT;
    }
    if (handler_count > (uint16_t)MB_POST_HANDLERS_MAX) {
        return MB_POST_VALIDATE_HANDLER_COUNT;
    }
    if (handler_count == 0u) {
        return MB_POST_VALIDATE_OK;
    }

    for (i = 0u; i < handler_count; i++) {
        MbPostWriteHandlerItem item;
        MB_TABLE_READ(item, items, i);
        if (!item.handler) {
            return MB_POST_VALIDATE_NULL_HANDLER;
        }
    }

    return MB_POST_VALIDATE_OK;
#endif
}

#if (!defined(MB_DISABLE_HOLDING_REGS) || !defined(MB_DISABLE_COILS))
static int8_t mb_post_mask_is_valid(mb_post_mask_t mask, uint16_t handler_count)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)mask;
    (void)handler_count;
    return MB_POST_VALIDATE_OK;
#else
    mb_post_mask_t declared = mb_post_declared_mask(handler_count);

    if (mask == (mb_post_mask_t)0u) {
        return MB_POST_VALIDATE_MASK;
    }
    if ((mask & (mb_post_mask_t)(~declared)) != (mb_post_mask_t)0u) {
        return MB_POST_VALIDATE_MASK;
    }
    return MB_POST_VALIDATE_OK;
#endif
}
#endif


#if !defined(MB_DISABLE_HOLDING_REGS)
static int8_t mb_validate_reg_post_write_rules(const MbRegPostWriteRule* items,
                                               uint16_t rule_count,
                                               const MbTableInfo* reg_table,
                                               uint16_t handler_count)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)rule_count;
    (void)reg_table;
    (void)handler_count;
    return MB_POST_VALIDATE_OK;
#else
    uint16_t i;
    uint16_t prev_end = 0u;

    if (!items) {
        return (rule_count == 0u) ? MB_POST_VALIDATE_OK : MB_POST_VALIDATE_EMPTY_RANGE;
    }

    for (i = 0u; i < rule_count; i++) {
        MbRegPostWriteRule rule;
        uint16_t first;
        uint16_t end;

        MB_TABLE_READ(rule, items, i);
        if (rule.reg_count == 0u) {
            return MB_POST_VALIDATE_EMPTY_RANGE;
        }

        first = rule.first_addr;
        if (!mb_u16_range_end(first, rule.reg_count, &end)) {
            return MB_POST_VALIDATE_ADDR_OVERFLOW;
        }

        if (i > 0u && first <= prev_end) {
            return MB_POST_VALIDATE_OVERLAP;
        }
        prev_end = end;

        if (mb_reg_access_span_is_covered(reg_table,
                                          0u,
                                          first,
                                          rule.reg_count) != 0) {
            return MB_POST_VALIDATE_RANGE_UNCOVERED;
        }

        {
            int8_t mask_status = mb_post_mask_is_valid(rule.post_mask, handler_count);
            if (mask_status != MB_POST_VALIDATE_OK) {
                return mask_status;
            }
        }
    }

    return MB_POST_VALIDATE_OK;
#endif
}
#endif


#if !defined(MB_DISABLE_COILS)
static int8_t mb_validate_coil_post_write_rules(const MbCoilPostWriteRule* items,
                                                uint16_t rule_count,
                                                const MbTableInfo* coil_table,
                                                uint16_t handler_count)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)rule_count;
    (void)coil_table;
    (void)handler_count;
    return MB_POST_VALIDATE_OK;
#else
    uint16_t i;
    uint16_t prev_end = 0u;

    if (!items) {
        return (rule_count == 0u) ? MB_POST_VALIDATE_OK : MB_POST_VALIDATE_EMPTY_RANGE;
    }

    for (i = 0u; i < rule_count; i++) {
        MbCoilPostWriteRule rule;
        uint16_t first;
        uint16_t end;

        MB_TABLE_READ(rule, items, i);
        if (rule.bit_count == 0u) {
            return MB_POST_VALIDATE_EMPTY_RANGE;
        }

        first = rule.first_addr;
        if (!mb_u16_range_end(first, rule.bit_count, &end)) {
            return MB_POST_VALIDATE_ADDR_OVERFLOW;
        }

        if (i > 0u && first <= prev_end) {
            return MB_POST_VALIDATE_OVERLAP;
        }
        prev_end = end;

        if (mb_bit_access_span_is_covered(coil_table,
                                          0u,
                                          first,
                                          rule.bit_count) != 0) {
            return MB_POST_VALIDATE_RANGE_UNCOVERED;
        }

        {
            int8_t mask_status = mb_post_mask_is_valid(rule.post_mask, handler_count);
            if (mask_status != MB_POST_VALIDATE_OK) {
                return mask_status;
            }
        }
    }

    return MB_POST_VALIDATE_OK;
#endif
}
#endif

#endif

#if defined(MB_FEATURE_BROADCAST_RANGES)
#if !defined(MB_DISABLE_HOLDING_REGS)
static int8_t mb_validate_broadcast_reg_rules(const MbBroadcastRegRule* items,
                                              uint16_t rule_count,
                                              const MbTableInfo* reg_table)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)rule_count;
    (void)reg_table;
    return 0;
#else
    uint16_t i;
    uint16_t prev_end = 0u;

    if (!items) {
        return (rule_count == 0u) ? 0 : -1;
    }

    for (i = 0u; i < rule_count; i++) {
        MbBroadcastRegRule rule;
        uint16_t first;
        uint16_t end;

        MB_TABLE_READ(rule, items, i);
        if (rule.reg_count == 0u) {
            return -1;
        }

        first = rule.first_addr;
        if (!mb_u16_range_end(first, rule.reg_count, &end)) {
            return -1;
        }
        if (i > 0u && first <= prev_end) {
            return -1;
        }
        prev_end = end;

        if (mb_reg_access_span_is_covered(reg_table, 0u, first, rule.reg_count) != 0) {
            return -1;
        }
    }

    return 0;
#endif
}
#endif


#if !defined(MB_DISABLE_COILS)
static int8_t mb_validate_broadcast_bit_rules(const MbBroadcastBitRule* items,
                                              uint16_t rule_count,
                                              const MbTableInfo* bit_table)
{
#if defined(MB_DISABLE_TABLE_VALIDATION)
    (void)items;
    (void)rule_count;
    (void)bit_table;
    return 0;
#else
    uint16_t i;
    uint16_t prev_end = 0u;

    if (!items) {
        return (rule_count == 0u) ? 0 : -1;
    }

    for (i = 0u; i < rule_count; i++) {
        MbBroadcastBitRule rule;
        uint16_t first;
        uint16_t end;

        MB_TABLE_READ(rule, items, i);
        if (rule.bit_count == 0u) {
            return -1;
        }

        first = rule.first_addr;
        if (!mb_u16_range_end(first, rule.bit_count, &end)) {
            return -1;
        }
        if (i > 0u && first <= prev_end) {
            return -1;
        }
        prev_end = end;

        if (mb_bit_access_span_is_covered(bit_table, 0u, first, rule.bit_count) != 0) {
            return -1;
        }
    }

    return 0;
#endif
}
#endif

#endif

static int8_t mb_table_ref_pair_invalid(const void* items, uint16_t count)
{
    return (items == NULL) != (count == 0u);
}

/**
 * @brief Builds register-map metadata from table references and validates tables.
 * @param out_map Input parameter.
 * @param refs Input parameter.
 * @return 0 on success, -1 on validation failure.
 */
int8_t mbBuildMap(MbTableMap* out_map, const MbTableRefs* refs)
{
    MbTableMap new_map = { 0 };
    uint16_t required_stage_bytes;
    const MbCoilItem* coils;
    const MbDiscreteInputItem* discrete_inputs;
    const MbHoldingRegItem* holding_regs;
    const MbInputRegItem* input_regs;
    const MbRegValidationRule* holding_reg_validations;
    const MbCoilValidationRule* coil_validations;
    const MbBitAccessRule* coil_access;
    const MbBitAccessRule* discrete_input_access;
    const MbRegAccessRule* holding_reg_access;
    const MbRegAccessRule* input_reg_access;
    uint16_t coils_count = 0u;
    uint16_t discrete_inputs_count = 0u;
    uint16_t holding_regs_count = 0u;
    uint16_t input_regs_count = 0u;
    uint16_t holding_reg_validations_count = 0u;
    uint16_t coil_validations_count = 0u;
    uint16_t coil_access_count = 0u;
    uint16_t discrete_input_access_count = 0u;
    uint16_t holding_reg_access_count = 0u;
    uint16_t input_reg_access_count = 0u;
#if defined(MB_FEATURE_BROADCAST_RANGES)
    const MbBroadcastRegRule* holding_reg_broadcast;
    const MbBroadcastBitRule* coil_broadcast;
    uint16_t holding_reg_broadcast_count = 0u;
    uint16_t coil_broadcast_count = 0u;
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    const MbPostWriteHandlerItem* post_write_handlers;
    const MbRegPostWriteRule* holding_reg_post_writes;
    const MbCoilPostWriteRule* coil_post_writes;
    uint16_t post_write_handlers_count = 0u;
    uint16_t holding_reg_post_writes_count = 0u;
    uint16_t coil_post_writes_count = 0u;
#endif

    if (!out_map || !refs) {
        return -1;
    }
#if MB_REFS_TRACK_DISABLED_FEATURES
    if (refs->disabled_feature_refs != 0u) {
        return -1;
    }
#endif

    coils = NULL;
    discrete_inputs = NULL;
    holding_regs = NULL;
    input_regs = NULL;
    holding_reg_validations = NULL;
    coil_validations = NULL;
    coil_access = NULL;
    discrete_input_access = NULL;
    holding_reg_access = NULL;
    input_reg_access = NULL;
#if defined(MB_FEATURE_BROADCAST_RANGES)
    holding_reg_broadcast = NULL;
    coil_broadcast = NULL;
#endif
#if !defined(MB_DISABLE_COILS)
    coils = refs->coils;
    coils_count = refs->coils_count;
#if MB_MAP_HAS_COIL_VALIDATIONS
    coil_validations = refs->coil_validations;
    coil_validations_count = refs->coil_validations_count;
#endif
#if MB_MAP_HAS_COIL_ACCESS
    coil_access = refs->coil_access;
    coil_access_count = refs->coil_access_count;
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
    coil_broadcast = refs->coil_broadcast;
    coil_broadcast_count = refs->coil_broadcast_count;
#endif
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
    discrete_inputs = refs->discrete_inputs;
    discrete_inputs_count = refs->discrete_inputs_count;
#if MB_MAP_HAS_DISCRETE_INPUT_ACCESS
    discrete_input_access = refs->discrete_input_access;
    discrete_input_access_count = refs->discrete_input_access_count;
#endif
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
    holding_regs = refs->holding_regs;
    holding_regs_count = refs->holding_regs_count;
#if MB_MAP_HAS_HOLDING_VALIDATIONS
    holding_reg_validations = refs->holding_reg_validations;
    holding_reg_validations_count = refs->holding_reg_validations_count;
#endif
#if MB_MAP_HAS_HOLDING_ACCESS
    holding_reg_access = refs->holding_reg_access;
    holding_reg_access_count = refs->holding_reg_access_count;
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
    holding_reg_broadcast = refs->holding_reg_broadcast;
    holding_reg_broadcast_count = refs->holding_reg_broadcast_count;
#endif
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
    input_regs = refs->input_regs;
    input_regs_count = refs->input_regs_count;
#if MB_MAP_HAS_INPUT_ACCESS
    input_reg_access = refs->input_reg_access;
    input_reg_access_count = refs->input_reg_access_count;
#endif
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    post_write_handlers = refs->post_write_handlers;
    post_write_handlers_count = refs->post_write_handlers_count;
    holding_reg_post_writes = NULL;
    coil_post_writes = NULL;
#if !defined(MB_DISABLE_HOLDING_REGS)
    holding_reg_post_writes = refs->holding_reg_post_writes;
    holding_reg_post_writes_count = refs->holding_reg_post_writes_count;
#endif
#if !defined(MB_DISABLE_COILS)
    coil_post_writes = refs->coil_post_writes;
    coil_post_writes_count = refs->coil_post_writes_count;
#endif
#endif

    if (mb_table_ref_pair_invalid(coils, coils_count) ||
        mb_table_ref_pair_invalid(discrete_inputs, discrete_inputs_count) ||
        mb_table_ref_pair_invalid(holding_regs, holding_regs_count) ||
        mb_table_ref_pair_invalid(input_regs, input_regs_count) ||
        mb_table_ref_pair_invalid(holding_reg_validations, holding_reg_validations_count) ||
        mb_table_ref_pair_invalid(coil_validations, coil_validations_count) ||
        mb_table_ref_pair_invalid(coil_access, coil_access_count) ||
        mb_table_ref_pair_invalid(discrete_input_access, discrete_input_access_count) ||
        mb_table_ref_pair_invalid(holding_reg_access, holding_reg_access_count) ||
        mb_table_ref_pair_invalid(input_reg_access, input_reg_access_count)) {
        return -1;
    }
#if defined(MB_FEATURE_BROADCAST_RANGES)
    if (mb_table_ref_pair_invalid(holding_reg_broadcast, holding_reg_broadcast_count) ||
        mb_table_ref_pair_invalid(coil_broadcast, coil_broadcast_count)) {
        return -1;
    }
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    if (mb_table_ref_pair_invalid(post_write_handlers, post_write_handlers_count) ||
        mb_table_ref_pair_invalid(holding_reg_post_writes, holding_reg_post_writes_count) ||
        mb_table_ref_pair_invalid(coil_post_writes, coil_post_writes_count)) {
        return -1;
    }
#endif

#if !defined(MB_DISABLE_COILS)
    new_map.coils = mbMakeCoilTableInfo(coils, coils_count);
#if MB_MAP_HAS_COIL_VALIDATIONS
    new_map.coil_validations = mbMakeCoilValidationTableInfo(coil_validations,
                                                             coil_validations_count);
#endif
#if MB_MAP_HAS_COIL_ACCESS
    new_map.coil_access = mbMakeBitAccessTableInfo(coil_access, coil_access_count);
#endif
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
    new_map.discrete_inputs = mbMakeDiscreteInputTableInfo(discrete_inputs, discrete_inputs_count);
#if MB_MAP_HAS_DISCRETE_INPUT_ACCESS
    new_map.discrete_input_access = mbMakeBitAccessTableInfo(discrete_input_access,
                                                             discrete_input_access_count);
#endif
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
    new_map.holding_regs = mbMakeHoldingRegTableInfo(holding_regs, holding_regs_count);
#if MB_MAP_HAS_HOLDING_VALIDATIONS
    new_map.holding_reg_validations = mbMakeRegValidationTableInfo(holding_reg_validations,
                                                                   holding_reg_validations_count);
#endif
#if MB_MAP_HAS_HOLDING_ACCESS
    new_map.holding_reg_access = mbMakeRegAccessTableInfo(holding_reg_access,
                                                          holding_reg_access_count);
#endif
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
    new_map.input_regs = mbMakeInputRegTableInfo(input_regs, input_regs_count);
#if MB_MAP_HAS_INPUT_ACCESS
    new_map.input_reg_access = mbMakeRegAccessTableInfo(input_reg_access,
                                                        input_reg_access_count);
#endif
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
#if !defined(MB_DISABLE_HOLDING_REGS)
    new_map.holding_reg_broadcast = mbMakeBroadcastRegTableInfo(holding_reg_broadcast,
                                                                holding_reg_broadcast_count);
#endif
#if !defined(MB_DISABLE_COILS)
    new_map.coil_broadcast = mbMakeBroadcastBitTableInfo(coil_broadcast,
                                                         coil_broadcast_count);
#endif
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    new_map.post_write_handlers = mbMakePostWriteHandlerTableInfo(post_write_handlers,
                                                                  post_write_handlers_count);
#if !defined(MB_DISABLE_HOLDING_REGS)
    new_map.holding_reg_post_writes = mbMakeRegPostWriteTableInfo(holding_reg_post_writes,
                                                                  holding_reg_post_writes_count);
#endif
#if !defined(MB_DISABLE_COILS)
    new_map.coil_post_writes = mbMakeCoilPostWriteTableInfo(coil_post_writes,
                                                            coil_post_writes_count);
#endif
#endif

    /* Validate all tables are sorted before binding */
#if !defined(MB_DISABLE_COILS)
    if (coils && mb_validate_bit_table_sorted(coils, new_map.coils.count) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 10u, 1u);
        return -1;
    }
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
    if (discrete_inputs && mb_validate_discrete_input_table_sorted(discrete_inputs, new_map.discrete_inputs.count) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 10u, 2u);
        return -1;
    }
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
    if (holding_regs && mb_validate_holding_reg_table_sorted(holding_regs,new_map.holding_regs.count) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 10u, 3u);
        return -1;
    }
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
    if (input_regs && mb_validate_input_reg_table_sorted(input_regs,new_map.input_regs.count) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 10u, 4u);
        return -1;
    }
#endif
#if MB_MAP_HAS_HOLDING_VALIDATIONS
    if (holding_reg_validations &&
        mb_validate_reg_validation_rules(holding_reg_validations,
                                         new_map.holding_reg_validations.count,
                                         &new_map.holding_regs) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 10u, 5u);
        return -1;
    }
#endif
#if MB_MAP_HAS_COIL_VALIDATIONS
    if (coil_validations &&
        mb_validate_coil_validation_rules(coil_validations,
                                          new_map.coil_validations.count,
                                          &new_map.coils) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 10u, 8u);
        return -1;
    }
#endif
#if MB_MAP_HAS_COIL_ACCESS
    if (coil_access &&
        mb_validate_bit_access_rules(coil_access,
                                     new_map.coil_access.count,
                                     &new_map.coils,
                                     0u) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 10u, 9u);
        return -1;
    }
#endif
#if MB_MAP_HAS_DISCRETE_INPUT_ACCESS
    if (discrete_input_access &&
        mb_validate_bit_access_rules(discrete_input_access,
                                     new_map.discrete_input_access.count,
                                     &new_map.discrete_inputs,
                                     1u) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 10u, 10u);
        return -1;
    }
#endif
#if MB_MAP_HAS_HOLDING_ACCESS
    if (holding_reg_access &&
        mb_validate_reg_access_rules(holding_reg_access,
                                     new_map.holding_reg_access.count,
                                     &new_map.holding_regs,
                                     0u) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 10u, 6u);
        return -1;
    }
#endif
#if MB_MAP_HAS_INPUT_ACCESS
    if (input_reg_access &&
        mb_validate_reg_access_rules(input_reg_access,
                                     new_map.input_reg_access.count,
                                     &new_map.input_regs,
                                     1u) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 10u, 7u);
        return -1;
    }
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
#if !defined(MB_DISABLE_HOLDING_REGS)
    if (holding_reg_broadcast &&
        mb_validate_broadcast_reg_rules(holding_reg_broadcast,
                                        new_map.holding_reg_broadcast.count,
                                        &new_map.holding_regs) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 14u, 1u);
        return -1;
    }
#endif
#if !defined(MB_DISABLE_COILS)
    if (coil_broadcast &&
        mb_validate_broadcast_bit_rules(coil_broadcast,
                                        new_map.coil_broadcast.count,
                                        &new_map.coils) != 0) {
        mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 14u, 2u);
        return -1;
    }
#endif
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    {
        int8_t post_status = mb_validate_post_write_handlers(post_write_handlers,
                                                             new_map.post_write_handlers.count);
        if (post_status != MB_POST_VALIDATE_OK) {
            MB_MAP_ASSERT(0); /* Invalid post-write handler table */
            mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 11u, (uint32_t)post_status);
            return -1;
        }
    }
#if !defined(MB_DISABLE_HOLDING_REGS)
    if (holding_reg_post_writes) {
        int8_t post_status = mb_validate_reg_post_write_rules(holding_reg_post_writes,
                                                              new_map.holding_reg_post_writes.count,
                                                              &new_map.holding_regs,
                                                              new_map.post_write_handlers.count);
        if (post_status != MB_POST_VALIDATE_OK) {
            MB_MAP_ASSERT(0); /* Invalid holding-register post-write rules */
            mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 12u, (uint32_t)post_status);
            return -1;
        }
    }
#endif
#if !defined(MB_DISABLE_COILS)
    if (coil_post_writes) {
        int8_t post_status = mb_validate_coil_post_write_rules(coil_post_writes,
                                                               new_map.coil_post_writes.count,
                                                               &new_map.coils,
                                                               new_map.post_write_handlers.count);
        if (post_status != MB_POST_VALIDATE_OK) {
            MB_MAP_ASSERT(0); /* Invalid coil post-write rules */
            mb_map_log_event(NULL, MB_EVT_MAP_BUILD_FAILED, MB_LOG_LVL_ERROR, 13u, (uint32_t)post_status);
            return -1;
        }
    }
#endif
#endif

    required_stage_bytes = mb_required_stage_bytes_from_map(&new_map);
    MB_MAP_ASSERT(required_stage_bytes <= MB_LONGEST_TYPE_BYTES);
    if (required_stage_bytes > MB_LONGEST_TYPE_BYTES) {
        mb_map_log_event(NULL,
                         MB_EVT_MAP_BUILD_FAILED,
                         MB_LOG_LVL_ERROR,
                         (uint32_t)required_stage_bytes,
                         (uint32_t)MB_LONGEST_TYPE_BYTES);
        return -1;
    }

    *out_map = new_map;
    return 0;
}

int8_t mbBuildAndBindMap(MbBase* mb,
                         MbTableMap* out_map,
                         const MbTableRefs* refs)
{
    if (!mb || !out_map || !refs) {
        return -1;
    }

    if (mbBuildMap(out_map, refs) != 0) {
        mbBindMap(mb, NULL);
        return -1;
    }

    mbBindMap(mb, out_map);
    return 0;
}

#endif /* !MB_STATIC_MAP_ONLY */

/* Preserve existing manual source lists in ordinary builds. Library systems
 * that compile every .c file see an empty standalone mb_map_runtime.c there.
 * In MB_STATIC_MAP_ONLY the builder above is empty and mb_map_runtime.c emits
 * the runtime implementation as its own translation unit. */
#if !defined(MB_STATIC_MAP_ONLY)
#define MB_MAP_RUNTIME_IMPLEMENTATION
#include "mb_map_runtime.c"
#endif
