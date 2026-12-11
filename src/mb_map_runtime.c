/*
 * Runtime-only table-map binding and binary lookup primitives.
 *
 * Keep this translation unit independent from mb_map.c so a static-map-only
 * firmware can link lookup/bind support without the startup builder and table
 * validators.
 */

/* Load the project overlay before testing its static-map option. */
#include "yambex/mb_config.h"

#if defined(MB_STATIC_MAP_ONLY) || defined(MB_MAP_RUNTIME_IMPLEMENTATION)

#include "yambex.h"
#include "yambex/mb_internal.h"
#include "yambex/mb_log.h"

#if MB_LOG_COMPILE_INFO
static uint8_t mb_map_runtime_is_tcp_mode(const MbBase* mb)
{
#if !defined(MB_ENABLE_TCP)
    (void)mb;
    return 0u;
#else
    return (mb && mb->protocol_mode == MB_MODE_TCP) ? 1u : 0u;
#endif
}

static void mb_map_runtime_log_bound(MbBase* mb, uint32_t total_items)
{
    uint8_t slave_or_unit = 0u;

    if (mb) {
#if defined(MB_ENABLE_TCP)
        if (mb_map_runtime_is_tcp_mode(mb)) {
            slave_or_unit = mb->tcp_unit_id;
        } else
#endif
        {
            slave_or_unit = mb->slave_address;
        }
    }

    MB_LOG_EVT(MB_LOG_LVL_INFO,
               MB_EVT_MAP_BOUND,
               mb_map_runtime_is_tcp_mode(mb) ? MB_MODE_TCP : MB_MODE_RTU,
               MB_LOG_DIR_INTERNAL,
               slave_or_unit,
               0u,
               0u,
               0u,
               NULL,
               0u,
               total_items,
               0u);
}
#endif

void mbBindMap(MbBase* mb, const MbTableMap* map)
{
#if MB_LOG_COMPILE_INFO
    uint32_t total_items;
#endif

    if (!mb) {
        return;
    }
    mb->reg_map = map;
#if MB_LOG_COMPILE_INFO
    total_items = 0u;
    if (map) {
#if !defined(MB_DISABLE_COILS)
        total_items += (uint32_t)map->coils.count;
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
        total_items += (uint32_t)map->discrete_inputs.count;
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
        total_items += (uint32_t)map->holding_regs.count;
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
        total_items += (uint32_t)map->input_regs.count;
#endif
    }
    mb_map_runtime_log_bound(mb, total_items);
#endif
}

#if defined(MB_TEST_TABLE_SEARCH_METRICS)
static uint32_t g_mb_test_table_search_comparisons;

void mbTestResetTableSearchComparisons(void)
{
    g_mb_test_table_search_comparisons = 0u;
}

uint32_t mbTestGetTableSearchComparisons(void)
{
    return g_mb_test_table_search_comparisons;
}

#define MB_TABLE_SEARCH_COUNT_COMPARISON() \
    do { g_mb_test_table_search_comparisons++; } while (0)
#else
#define MB_TABLE_SEARCH_COUNT_COMPARISON() do { } while (0)
#endif

#if MB_HAVE_READ_CATEGORIES || MB_HAVE_WRITE_CATEGORIES
typedef struct {
    uint16_t addr;
    mb_reg_len_t len;
} MbDescriptorPrefix;

uint16_t mb_find_first_descriptor(const MbTableInfo* tbl,
                                  uint16_t req_start,
                                  uint16_t descriptor_size)
{
    uint16_t lo = 0u;
    uint16_t hi = tbl ? tbl->count : 0u;

    while (lo < hi) {
        uint16_t mid = (uint16_t)(lo + (uint16_t)((hi - lo) / 2u));
        MbDescriptorPrefix item;
        uint16_t item_end;
        const uint8_t* item_ptr = (const uint8_t*)tbl->items +
                                  (size_t)mid * descriptor_size;

        MB_TABLE_SEARCH_COUNT_COMPARISON();

#if MB_ON_AVR && !defined(MB_TABLE_IN_RAM)
        memcpy_P(&item, item_ptr, sizeof(item));
#else
        memcpy(&item, item_ptr, sizeof(item));
#endif
        if (!mb_u16_range_end(item.addr, MB_REG_LEN_VALUE(item.len), &item_end)) {
            hi = mid;
            continue;
        }

        if (item_end < req_start) {
            lo = (uint16_t)(mid + 1u);
        } else {
            hi = mid;
        }
    }

    return lo;
}
#endif

typedef struct {
    uint16_t first_addr;
    uint16_t item_count;
} MbRangeRulePrefix;

#if MB_RUNTIME_REG_VALUE_VALIDATION || MB_RUNTIME_COIL_VALUE_VALIDATION || (MB_HAVE_REG_WRITE_CATEGORIES && MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
/* Both validation record types begin with uint16_t first_addr. */
static uint16_t validation_address(const void* items, size_t stride, uint16_t i)
{
    uint16_t addr;
    const uint8_t* source = (const uint8_t*)items + stride * i;
#if MB_ON_AVR && !defined(MB_TABLE_IN_RAM)
    memcpy_P(&addr, source, sizeof(addr));
#else
    memcpy(&addr, source, sizeof(addr));
#endif
    return addr;
}

uint16_t mb_validation_start(const void* items, uint16_t count, size_t stride,
                             uint16_t max_span, uint16_t addr, uint16_t* cursor)
{
    uint32_t past_addr = (uint32_t)addr + 1u;
    uint16_t lower;
    uint16_t lo = *cursor, hi = count;

    if (!max_span) return 0u;
    /* Earlier rules end before addr, even if they have the maximum span. */
    lower = past_addr > max_span ? (uint16_t)(past_addr - max_span) : 0u;
    if (lo == UINT16_MAX) {
        lo = 0u;
    } else {
        /* Successive addresses usually move the lower bound by zero or one. */
        if (lo == count || validation_address(items, stride, lo) >= lower) return lo;
        ++lo;
        if (lo == count || validation_address(items, stride, lo) >= lower) {
            *cursor = lo;
            return lo;
        }
        ++lo;
    }
    while (lo < hi) {
        uint16_t mid = (uint16_t)(lo + (hi - lo) / 2u);
        if (validation_address(items, stride, mid) < lower) lo = (uint16_t)(mid + 1u);
        else hi = mid;
    }
    *cursor = lo;
    return lo;
}
#endif

uint16_t mb_find_first_range_rule(const void* items,
                                  uint16_t item_count,
                                  uint16_t item_size,
                                  uint16_t req_start)
{
    uint16_t lo = 0u;
    uint16_t hi = item_count;

    if (!items || item_size < (uint16_t)sizeof(MbRangeRulePrefix)) {
        return item_count;
    }

    while (lo < hi) {
        uint16_t mid = (uint16_t)(lo + (uint16_t)((hi - lo) / 2u));
        MbRangeRulePrefix item;
        uint16_t item_end;
        const uint8_t* item_ptr = (const uint8_t*)items + (size_t)mid * item_size;

        MB_TABLE_SEARCH_COUNT_COMPARISON();

#if MB_ON_AVR && !defined(MB_TABLE_IN_RAM)
        memcpy_P(&item, item_ptr, sizeof(item));
#else
        memcpy(&item, item_ptr, sizeof(item));
#endif
        if (!mb_u16_range_end(item.first_addr, item.item_count, &item_end)) {
            hi = mid;
            continue;
        }

        if (item_end < req_start) {
            lo = (uint16_t)(mid + 1u);
        } else {
            hi = mid;
        }
    }

    return lo;
}

#else
typedef int mb_map_runtime_empty_translation_unit;
#endif /* MB_STATIC_MAP_ONLY || MB_MAP_RUNTIME_IMPLEMENTATION */
