/**
 * @file mb_register_map.h
 * @brief Register-map metadata structures and sized table helper API.
 *
 * File responsibility:
 *   - defines the raw table-reference bundle used by application code
 *   - defines the derived runtime metadata structures used by the core
 *   - provides low-level helpers for deriving count / min_addr / max_addr
 *
 * Expected user flow:
 *   1. Define `MbHoldingRegItem[]`,
 *      `MbInputRegItem[]`, `MbCoilItem[]`, and/or
 *      `MbDiscreteInputItem[]` tables.
 *   2. Initialize `MbTableRefs` with `mbTableRefsInit()`.
 *   3. Assign only the categories you use via `mbTableRefsSet*()`.
 *   4. Pass that bundle to `mbBuildMap()`.
 *
 * Important boundary:
 *   - helpers in this header do not validate sorting, overlap, or work-buffer
 *     fit; those checks belong to `mbBuildMap()` in the core.
 */

#ifndef MB_REGISTER_MAP_H
#define MB_REGISTER_MAP_H

#include <stddef.h>
#include <stdint.h>

#include "mb_table_port.h"
#include "mb_register_item.h"
#include "mb_bit_item.h"
#include "mb_post_write.h"

#ifdef __cplusplus
template <typename T, size_t N>
static inline constexpr uint16_t mbTableArrayCount(const T (&)[N])
{
    static_assert(N > 0u && N <= 65535u, "table array size is out of range");
    return (uint16_t)N;
}

extern "C" {
#endif

/**
 * @brief Derived metadata for one bound table category.
 *
 * This structure stores the table pointer together with the precomputed item
 * count and address span. The core uses this metadata during request-range
 * checks and table traversal.
 *
 * Empty-table semantics:
 * - `items == NULL`
 * - `count == 0`
 * - `min_addr == 0`
 * - `max_addr == 0`
 *
 * The metadata does not imply ownership of the underlying table storage.
 */
typedef struct {
    const void* items;     /* Typed descriptor table pointer */
    uint16_t    count;     /* Number of active entries */
    uint16_t    min_addr;  /* Minimum address (inclusive) */
    uint16_t    max_addr;  /* Maximum address (inclusive) */
} MbTableInfo;

typedef struct {
    const MbRegValidationRule* items;
    uint16_t count;
    uint16_t max_span; /* Zero selects the full scan for legacy explicit maps. */
} MbRegValidationTableInfo;

typedef struct {
    const MbRegAccessRule* items;
    uint16_t count;
} MbRegAccessTableInfo;

typedef struct {
    const MbBitAccessRule* items;
    uint16_t count;
} MbBitAccessTableInfo;

typedef struct {
    const MbCoilValidationRule* items;
    uint16_t count;
    uint16_t max_span; /* Zero selects the full scan for legacy explicit maps. */
} MbCoilValidationTableInfo;

#if defined(MB_FEATURE_BROADCAST_RANGES)
typedef struct {
    uint16_t first_addr;
    uint16_t reg_count;
} MbBroadcastRegRule;

typedef struct {
    uint16_t first_addr;
    uint16_t bit_count;
} MbBroadcastBitRule;

typedef struct {
    const MbBroadcastRegRule* items;
    uint16_t count;
} MbBroadcastRegTableInfo;

typedef struct {
    const MbBroadcastBitRule* items;
    uint16_t count;
} MbBroadcastBitTableInfo;

#define MB_BROADCAST_REG(first_addr_v, reg_count_v) \
    { (uint16_t)(first_addr_v), (uint16_t)(reg_count_v) }

#define MB_BROADCAST_COIL(first_addr_v, bit_count_v) \
    { (uint16_t)(first_addr_v), (uint16_t)(bit_count_v) }

#endif

#if defined(MB_FEATURE_POST_WRITE_HOOKS)
typedef struct {
    const MbPostWriteHandlerItem* items;
    uint16_t count;
} MbPostWriteHandlerTableInfo;

typedef struct {
    const MbRegPostWriteRule* items;
    uint16_t count;
} MbRegPostWriteTableInfo;

typedef struct {
    const MbCoilPostWriteRule* items;
    uint16_t count;
} MbCoilPostWriteTableInfo;
#endif

/**
 * @brief Full runtime map metadata bundle used by the core.
 *
 * Each field corresponds to one Modbus data category. The values are derived
 * from raw application tables during `mbBuildMap()` and are later bound
 * into `MbBase`.
 *
 * This is runtime metadata, not a user-authored descriptor format.
 */
typedef struct {
#if defined(MB_DISABLE_COILS) && defined(MB_DISABLE_DISCRETE_INPUTS) && \
    defined(MB_DISABLE_HOLDING_REGS) && defined(MB_DISABLE_INPUT_REGS) && \
    !defined(MB_FEATURE_POST_WRITE_HOOKS)
    uint8_t unused;
#endif
#if !defined(MB_DISABLE_COILS)
    MbTableInfo coils;
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
    MbTableInfo discrete_inputs;
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
    MbTableInfo holding_regs;
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
    MbTableInfo input_regs;
#endif
#if MB_MAP_HAS_HOLDING_VALIDATIONS
    MbRegValidationTableInfo holding_reg_validations;
#endif
#if MB_MAP_HAS_COIL_VALIDATIONS
    MbCoilValidationTableInfo coil_validations;
#endif
#if MB_MAP_HAS_COIL_ACCESS
    MbBitAccessTableInfo coil_access;
#endif
#if MB_MAP_HAS_DISCRETE_INPUT_ACCESS
    MbBitAccessTableInfo discrete_input_access;
#endif
#if MB_MAP_HAS_HOLDING_ACCESS
    MbRegAccessTableInfo holding_reg_access;
#endif
#if MB_MAP_HAS_INPUT_ACCESS
    MbRegAccessTableInfo input_reg_access;
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
#if !defined(MB_DISABLE_HOLDING_REGS)
    MbBroadcastRegTableInfo holding_reg_broadcast;
#endif
#if !defined(MB_DISABLE_COILS)
    MbBroadcastBitTableInfo coil_broadcast;
#endif
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    MbPostWriteHandlerTableInfo post_write_handlers;
#if !defined(MB_DISABLE_HOLDING_REGS)
    MbRegPostWriteTableInfo holding_reg_post_writes;
#endif
#if !defined(MB_DISABLE_COILS)
    MbCoilPostWriteTableInfo coil_post_writes;
#endif
#endif
} MbTableMap;

/**
 * @brief Sized table-reference bundle provided by application code.
 *
 * Every pointer is paired with its exact active item count. Tables contain no
 * terminator rows. A missing category is represented by NULL plus count zero.
 *
 * Unlike `MbTableMap`, this structure contains no derived metadata.
 */
typedef struct {
#if defined(MB_DISABLE_COILS) && defined(MB_DISABLE_DISCRETE_INPUTS) && \
    defined(MB_DISABLE_HOLDING_REGS) && defined(MB_DISABLE_INPUT_REGS) && \
    !defined(MB_FEATURE_POST_WRITE_HOOKS)
    uint8_t unused;
#endif
#if !defined(MB_DISABLE_COILS)
    const MbCoilItem* coils;
    uint16_t coils_count;
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
    const MbDiscreteInputItem* discrete_inputs;
    uint16_t discrete_inputs_count;
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
    const MbHoldingRegItem* holding_regs;
    uint16_t holding_regs_count;
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
    const MbInputRegItem* input_regs;
    uint16_t input_regs_count;
#endif
#if MB_MAP_HAS_HOLDING_VALIDATIONS
    const MbRegValidationRule* holding_reg_validations;
    uint16_t holding_reg_validations_count;
#endif
#if MB_MAP_HAS_COIL_VALIDATIONS
    const MbCoilValidationRule* coil_validations;
    uint16_t coil_validations_count;
#endif
#if MB_MAP_HAS_COIL_ACCESS
    const MbBitAccessRule* coil_access;
    uint16_t coil_access_count;
#endif
#if MB_MAP_HAS_DISCRETE_INPUT_ACCESS
    const MbBitAccessRule* discrete_input_access;
    uint16_t discrete_input_access_count;
#endif
#if MB_MAP_HAS_HOLDING_ACCESS
    const MbRegAccessRule* holding_reg_access;
    uint16_t holding_reg_access_count;
#endif
#if MB_MAP_HAS_INPUT_ACCESS
    const MbRegAccessRule* input_reg_access;
    uint16_t input_reg_access_count;
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
#if !defined(MB_DISABLE_HOLDING_REGS)
    const MbBroadcastRegRule* holding_reg_broadcast;
    uint16_t holding_reg_broadcast_count;
#endif
#if !defined(MB_DISABLE_COILS)
    const MbBroadcastBitRule* coil_broadcast;
    uint16_t coil_broadcast_count;
#endif
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    const MbPostWriteHandlerItem* post_write_handlers;
    uint16_t post_write_handlers_count;
#if !defined(MB_DISABLE_HOLDING_REGS)
    const MbRegPostWriteRule* holding_reg_post_writes;
    uint16_t holding_reg_post_writes_count;
#endif
#if !defined(MB_DISABLE_COILS)
    const MbCoilPostWriteRule* coil_post_writes;
    uint16_t coil_post_writes_count;
#endif
#endif
#if MB_REFS_TRACK_DISABLED_FEATURES
    uint8_t disabled_feature_refs;
#endif
} MbTableRefs;

#ifdef __cplusplus
#define MB_TABLE_ARRAY_COUNT(arrayv) mbTableArrayCount(arrayv)
#elif defined(__GNUC__)
#define MB_TABLE_ARRAY_COUNT(arrayv) \
    ((uint16_t)((sizeof(arrayv) / sizeof((arrayv)[0])) + \
        (size_t)(0u * sizeof(char[(!__builtin_types_compatible_p( \
            __typeof__(arrayv), __typeof__(&(arrayv)[0])) && \
            (sizeof(arrayv) / sizeof((arrayv)[0])) > 0u && \
            (sizeof(arrayv) / sizeof((arrayv)[0])) <= 65535u) ? 1 : -1]))))
#else
#define MB_TABLE_ARRAY_COUNT(arrayv) \
    ((uint16_t)(sizeof(arrayv) / sizeof((arrayv)[0])))
#endif

static inline MbTableRefs mbTableRefsInit(void)
{
#if defined(__cplusplus)
    MbTableRefs refs = {};
#else
    MbTableRefs refs = { 0 };
#endif
    return refs;
}

#define MB_DEFINE_TABLE_REFS_COUNT_SETTER(name, type, field) \
    static inline void name##Count(MbTableRefs* refs, const type* items, uint16_t count) \
    { \
        if (refs) { \
            refs->field = items; \
            refs->field##_count = count; \
        } \
    }

#define MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(name, type) \
    static inline void name##Count(MbTableRefs* refs, const type* items, uint16_t count) \
    { \
        (void)refs; \
        (void)items; \
        (void)count; \
    }

#define MB_DEFINE_REJECTED_TABLE_REFS_COUNT_SETTER(name, type) \
    static inline void name##Count(MbTableRefs* refs, const type* items, uint16_t count) \
    { \
        if (refs && (items || count != 0u)) { \
            refs->disabled_feature_refs = 1u; \
        } \
    }

#if !defined(MB_DISABLE_COILS)
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoils, MbCoilItem, coils)
#if MB_MAP_HAS_COIL_VALIDATIONS
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoilValidations, MbCoilValidationRule, coil_validations)
#else
MB_DEFINE_REJECTED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoilValidations, MbCoilValidationRule)
#endif
#if MB_MAP_HAS_COIL_ACCESS
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoilAccess, MbBitAccessRule, coil_access)
#else
MB_DEFINE_REJECTED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoilAccess, MbBitAccessRule)
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoilBroadcast, MbBroadcastBitRule, coil_broadcast)
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoilPostWrites, MbCoilPostWriteRule, coil_post_writes)
#endif
#else
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoils, MbCoilItem)
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoilValidations, MbCoilValidationRule)
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoilAccess, MbBitAccessRule)
#if defined(MB_FEATURE_BROADCAST_RANGES)
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoilBroadcast, MbBroadcastBitRule)
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetCoilPostWrites, MbCoilPostWriteRule)
#endif
#endif

#if !defined(MB_DISABLE_DISCRETE_INPUTS)
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetDiscreteInputs, MbDiscreteInputItem, discrete_inputs)
#if MB_MAP_HAS_DISCRETE_INPUT_ACCESS
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetDiscreteInputAccess, MbBitAccessRule, discrete_input_access)
#else
MB_DEFINE_REJECTED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetDiscreteInputAccess, MbBitAccessRule)
#endif
#else
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetDiscreteInputs, MbDiscreteInputItem)
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetDiscreteInputAccess, MbBitAccessRule)
#endif

#if !defined(MB_DISABLE_HOLDING_REGS)
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegs, MbHoldingRegItem, holding_regs)
#if MB_MAP_HAS_HOLDING_VALIDATIONS
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegValidations, MbRegValidationRule, holding_reg_validations)
#else
MB_DEFINE_REJECTED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegValidations, MbRegValidationRule)
#endif
#if MB_MAP_HAS_HOLDING_ACCESS
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegAccess, MbRegAccessRule, holding_reg_access)
#else
MB_DEFINE_REJECTED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegAccess, MbRegAccessRule)
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegBroadcast, MbBroadcastRegRule, holding_reg_broadcast)
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegPostWrites, MbRegPostWriteRule, holding_reg_post_writes)
#endif
#else
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegs, MbHoldingRegItem)
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegValidations, MbRegValidationRule)
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegAccess, MbRegAccessRule)
#if defined(MB_FEATURE_BROADCAST_RANGES)
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegBroadcast, MbBroadcastRegRule)
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetHoldingRegPostWrites, MbRegPostWriteRule)
#endif
#endif

#if !defined(MB_DISABLE_INPUT_REGS)
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetInputRegs, MbInputRegItem, input_regs)
#if MB_MAP_HAS_INPUT_ACCESS
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetInputRegAccess, MbRegAccessRule, input_reg_access)
#else
MB_DEFINE_REJECTED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetInputRegAccess, MbRegAccessRule)
#endif
#else
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetInputRegs, MbInputRegItem)
MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER(mbTableRefsSetInputRegAccess, MbRegAccessRule)
#endif

#if defined(MB_FEATURE_POST_WRITE_HOOKS)
MB_DEFINE_TABLE_REFS_COUNT_SETTER(mbTableRefsSetPostWriteHandlers,
                                  MbPostWriteHandlerItem,
                                  post_write_handlers)
#endif

#undef MB_DEFINE_TABLE_REFS_COUNT_SETTER
#undef MB_DEFINE_DISABLED_TABLE_REFS_COUNT_SETTER
#undef MB_DEFINE_REJECTED_TABLE_REFS_COUNT_SETTER

/** Expands a C/C++ array into the pointer/count pair expected below. */
#define MB_TABLE_ARRAY(arrayv) (arrayv), MB_TABLE_ARRAY_COUNT(arrayv)

/**
 * @brief Sets all holding-register table references in one call.
 *
 * Pass NULL, 0 for each optional table that is not used. Pointer arguments
 * (including arrays passed through helper functions) always need an explicit
 * count. For an array visible at the call site, MB_TABLE_ARRAY(array) supplies
 * both arguments without changing this function's fixed signature.
 */
static inline void mbTableRefsSetHoldingRegs(MbTableRefs* refs,
                                             const MbHoldingRegItem* items,
                                             uint16_t item_count,
                                             const MbRegAccessRule* access,
                                             uint16_t access_count,
                                             const MbRegValidationRule* validations,
                                             uint16_t validation_count)
{
    mbTableRefsSetHoldingRegsCount(refs, items, item_count);
    mbTableRefsSetHoldingRegAccessCount(refs, access, access_count);
    mbTableRefsSetHoldingRegValidationsCount(refs, validations, validation_count);
}

/** @brief Sets input-register descriptors and optional access rules. */
static inline void mbTableRefsSetInputRegs(MbTableRefs* refs,
                                           const MbInputRegItem* items,
                                           uint16_t item_count,
                                           const MbRegAccessRule* access,
                                           uint16_t access_count)
{
    mbTableRefsSetInputRegsCount(refs, items, item_count);
    mbTableRefsSetInputRegAccessCount(refs, access, access_count);
}

/** @brief Sets coil descriptors and optional access/validation rules. */
static inline void mbTableRefsSetCoils(MbTableRefs* refs,
                                       const MbCoilItem* items,
                                       uint16_t item_count,
                                       const MbBitAccessRule* access,
                                       uint16_t access_count,
                                       const MbCoilValidationRule* validations,
                                       uint16_t validation_count)
{
    mbTableRefsSetCoilsCount(refs, items, item_count);
    mbTableRefsSetCoilAccessCount(refs, access, access_count);
    mbTableRefsSetCoilValidationsCount(refs, validations, validation_count);
}

/** @brief Sets discrete-input descriptors and optional access rules. */
static inline void mbTableRefsSetDiscreteInputs(MbTableRefs* refs,
                                                const MbDiscreteInputItem* items,
                                                uint16_t item_count,
                                                const MbBitAccessRule* access,
                                                uint16_t access_count)
{
    mbTableRefsSetDiscreteInputsCount(refs, items, item_count);
    mbTableRefsSetDiscreteInputAccessCount(refs, access, access_count);
}

#define mbTableRefsSetCoilValidations(refsp, arrayv) \
    mbTableRefsSetCoilValidationsCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#define mbTableRefsSetCoilAccess(refsp, arrayv) \
    mbTableRefsSetCoilAccessCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#define mbTableRefsSetDiscreteInputAccess(refsp, arrayv) \
    mbTableRefsSetDiscreteInputAccessCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#define mbTableRefsSetHoldingRegValidations(refsp, arrayv) \
    mbTableRefsSetHoldingRegValidationsCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#define mbTableRefsSetHoldingRegAccess(refsp, arrayv) \
    mbTableRefsSetHoldingRegAccessCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#define mbTableRefsSetInputRegAccess(refsp, arrayv) \
    mbTableRefsSetInputRegAccessCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#if defined(MB_FEATURE_BROADCAST_RANGES)
#define mbTableRefsSetHoldingRegBroadcast(refsp, arrayv) \
    mbTableRefsSetHoldingRegBroadcastCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#define mbTableRefsSetCoilBroadcast(refsp, arrayv) \
    mbTableRefsSetCoilBroadcastCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
#define mbTableRefsSetPostWriteHandlers(refsp, arrayv) \
    mbTableRefsSetPostWriteHandlersCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#define mbTableRefsSetHoldingRegPostWrites(refsp, arrayv) \
    mbTableRefsSetHoldingRegPostWritesCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#define mbTableRefsSetCoilPostWrites(refsp, arrayv) \
    mbTableRefsSetCoilPostWritesCount((refsp), (arrayv), MB_TABLE_ARRAY_COUNT(arrayv))
#endif

/**
 * @brief Derives runtime metadata for one holding-register table.
 *
 * The helper computes:
 * - the original table pointer,
 * - the active item count,
 * - the minimum start address,
 * - the maximum inclusive end address across all items.
 *
 * Empty-table result:
 * - `items = NULL`
 * - `count = 0`
 * - `min_addr = 0`
 * - `max_addr = 0`
 *
 * The exact active count is supplied by the caller. This helper does not
 * validate sorting or overlap; those guarantees are enforced by `mbBuildMap()`.
 *
 * @param items `MbHoldingRegItem[]` table or NULL when count is zero.
 * @param count Exact number of active entries.
 * @return Derived table metadata for the provided register table.
 */
static inline MbTableInfo mbMakeHoldingRegTableInfo(const MbHoldingRegItem* items,
                                                    uint16_t count)
{
    MbTableInfo info;
    uint16_t i;
    MbHoldingRegItem item;

    info.items = items;
    info.count = count;
    info.min_addr = 0u;
    info.max_addr = 0u;
    if (!items || count == 0u) {
        info.items = NULL;
        info.count = 0u;
        return info;
    }

    MB_TABLE_READ(item, items, 0u);
    info.min_addr = item.addr;
    info.max_addr = (uint16_t)(item.addr + MB_REG_LEN_VALUE(item.len) - 1u);
    for (i = 1u; i < count; i++) {
        uint16_t item_min;
        uint16_t item_max;

        MB_TABLE_READ(item, items, i);
        item_min = item.addr;
        item_max = (uint16_t)(item.addr + MB_REG_LEN_VALUE(item.len) - 1u);

        if (item_min < info.min_addr) {
            info.min_addr = item_min;
        }
        if (item_max > info.max_addr) {
            info.max_addr = item_max;
        }
    }

    return info;
}

/**
 * @brief Derives runtime metadata for one input-register table.
 *
 * @param items `MbInputRegItem[]` table or NULL when count is zero.
 * @param count Exact number of active entries.
 * @return Derived table metadata for the provided input-register table.
 */
static inline MbTableInfo mbMakeInputRegTableInfo(const MbInputRegItem* items,
                                                  uint16_t count)
{
    MbTableInfo info;
    uint16_t i;
    MbInputRegItem item;

    info.items = items;
    info.count = count;
    info.min_addr = 0u;
    info.max_addr = 0u;
    if (!items || count == 0u) {
        info.items = NULL;
        info.count = 0u;
        return info;
    }

    MB_TABLE_READ(item, items, 0u);
    info.min_addr = item.addr;
    info.max_addr = (uint16_t)(item.addr + MB_REG_LEN_VALUE(item.len) - 1u);
    for (i = 1u; i < count; i++) {
        uint16_t item_min;
        uint16_t item_max;

        MB_TABLE_READ(item, items, i);
        item_min = item.addr;
        item_max = (uint16_t)(item.addr + MB_REG_LEN_VALUE(item.len) - 1u);

        if (item_min < info.min_addr) {
            info.min_addr = item_min;
        }
        if (item_max > info.max_addr) {
            info.max_addr = item_max;
        }
    }

    return info;
}

/**
 * @brief Derives runtime metadata for one coil table.
 *
 * The helper computes:
 * - the original table pointer,
 * - the active item count,
 * - the minimum start address,
 * - the maximum inclusive end address across all items.
 *
 * Empty-table result:
 * - `items = NULL`
 * - `count = 0`
 * - `min_addr = 0`
 * - `max_addr = 0`
 *
 * The exact active count is supplied by the caller. This helper does not
 * validate sorting or overlap; those guarantees are enforced by `mbBuildMap()`.
 *
 * @param items `MbCoilItem[]` table or NULL when count is zero.
 * @param count Exact number of active entries.
 * @return Derived table metadata for the provided coil table.
 */
static inline MbTableInfo mbMakeCoilTableInfo(const MbCoilItem* items,
                                              uint16_t count)
{
    MbTableInfo info;
    uint16_t i;
    MbCoilItem item;

    info.items = items;
    info.count = count;
    info.min_addr = 0u;
    info.max_addr = 0u;
    if (!items || count == 0u) {
        info.items = NULL;
        info.count = 0u;
        return info;
    }

    MB_TABLE_READ(item, items, 0u);
    info.min_addr = item.addr;
    info.max_addr = (uint16_t)(item.addr + MB_BIT_LEN_VALUE(item.len) - 1u);
    for (i = 1u; i < count; i++) {
        uint16_t item_min;
        uint16_t item_max;

        MB_TABLE_READ(item, items, i);
        item_min = item.addr;
        item_max = (uint16_t)(item.addr + MB_BIT_LEN_VALUE(item.len) - 1u);

        if (item_min < info.min_addr) {
            info.min_addr = item_min;
        }
        if (item_max > info.max_addr) {
            info.max_addr = item_max;
        }
    }

    return info;
}

static inline MbTableInfo mbMakeBitTableInfo(const MbCoilItem* items,
                                             uint16_t count)
{
    return mbMakeCoilTableInfo(items, count);
}

static inline MbTableInfo mbMakeDiscreteInputTableInfo(const MbDiscreteInputItem* items,
                                                       uint16_t count)
{
    MbTableInfo info;
    uint16_t i;
    MbDiscreteInputItem item;

    info.items = items;
    info.count = count;
    info.min_addr = 0u;
    info.max_addr = 0u;
    if (!items || count == 0u) {
        info.items = NULL;
        info.count = 0u;
        return info;
    }

    MB_TABLE_READ(item, items, 0u);
    info.min_addr = item.addr;
    info.max_addr = (uint16_t)(item.addr + MB_BIT_LEN_VALUE(item.len) - 1u);
    for (i = 1u; i < count; i++) {
        uint16_t item_min;
        uint16_t item_max;

        MB_TABLE_READ(item, items, i);
        item_min = item.addr;
        item_max = (uint16_t)(item.addr + MB_BIT_LEN_VALUE(item.len) - 1u);

        if (item_min < info.min_addr) {
            info.min_addr = item_min;
        }
        if (item_max > info.max_addr) {
            info.max_addr = item_max;
        }
    }

    return info;
}

static inline MbRegValidationTableInfo mbMakeRegValidationTableInfo(const MbRegValidationRule* items,
                                                                    uint16_t count)
{
    MbRegValidationTableInfo info;
    info.max_span = 0u;
    info.items = items;
    info.count = count;
    if (!items || info.count == 0u) {
        info.items = NULL;
        info.count = 0u;
    }
    for (uint16_t i = 0u; i < info.count; ++i) {
        MbRegValidationRule rule;
        MB_TABLE_READ(rule, items, i);
        if (info.max_span < rule.reg_count) info.max_span = rule.reg_count;
    }
    return info;
}

static inline MbRegAccessTableInfo mbMakeRegAccessTableInfo(const MbRegAccessRule* items,
                                                            uint16_t count)
{
    MbRegAccessTableInfo info;
    info.items = items;
    info.count = count;
    if (!items || info.count == 0u) {
        info.items = NULL;
        info.count = 0u;
    }
    return info;
}

static inline MbBitAccessTableInfo mbMakeBitAccessTableInfo(const MbBitAccessRule* items,
                                                            uint16_t count)
{
    MbBitAccessTableInfo info;
    info.items = items;
    info.count = count;
    if (!items || info.count == 0u) {
        info.items = NULL;
        info.count = 0u;
    }
    return info;
}

static inline MbCoilValidationTableInfo mbMakeCoilValidationTableInfo(const MbCoilValidationRule* items,
                                                                      uint16_t count)
{
    MbCoilValidationTableInfo info;
    info.max_span = 0u;
    info.items = items;
    info.count = count;
    if (!items || info.count == 0u) {
        info.items = NULL;
        info.count = 0u;
    }
    for (uint16_t i = 0u; i < info.count; ++i) {
        MbCoilValidationRule rule;
        MB_TABLE_READ(rule, items, i);
        if (info.max_span < rule.bit_count) info.max_span = rule.bit_count;
    }
    return info;
}

#if defined(MB_FEATURE_BROADCAST_RANGES)
static inline MbBroadcastRegTableInfo mbMakeBroadcastRegTableInfo(const MbBroadcastRegRule* items,
                                                                  uint16_t count)
{
    MbBroadcastRegTableInfo info;
    info.items = items;
    info.count = count;
    if (!items || info.count == 0u) {
        info.items = NULL;
        info.count = 0u;
    }
    return info;
}

static inline MbBroadcastBitTableInfo mbMakeBroadcastBitTableInfo(const MbBroadcastBitRule* items,
                                                                  uint16_t count)
{
    MbBroadcastBitTableInfo info;
    info.items = items;
    info.count = count;
    if (!items || info.count == 0u) {
        info.items = NULL;
        info.count = 0u;
    }
    return info;
}
#endif

#if defined(MB_FEATURE_POST_WRITE_HOOKS)
static inline MbPostWriteHandlerTableInfo mbMakePostWriteHandlerTableInfo(const MbPostWriteHandlerItem* items,
                                                                          uint16_t count)
{
    MbPostWriteHandlerTableInfo info;
    info.items = items;
    info.count = count;
    if (!items || info.count == 0u) {
        info.items = NULL;
        info.count = 0u;
    }
    return info;
}

static inline MbRegPostWriteTableInfo mbMakeRegPostWriteTableInfo(const MbRegPostWriteRule* items,
                                                                  uint16_t count)
{
    MbRegPostWriteTableInfo info;
    info.items = items;
    info.count = count;
    if (!items || info.count == 0u) {
        info.items = NULL;
        info.count = 0u;
    }
    return info;
}

static inline MbCoilPostWriteTableInfo mbMakeCoilPostWriteTableInfo(const MbCoilPostWriteRule* items,
                                                                    uint16_t count)
{
    MbCoilPostWriteTableInfo info;
    info.items = items;
    info.count = count;
    if (!items || info.count == 0u) {
        info.items = NULL;
        info.count = 0u;
    }
    return info;
}
#endif

#ifdef __cplusplus
}

#if (!MB_ON_AVR) || defined(MB_TABLE_IN_RAM)
#define MB_HAS_CPP_TABLE_CONSTEXPR 1

enum {
    MB_CPP_TABLE_CHECK_OK = 0u,
    MB_CPP_TABLE_CHECK_ZERO_LENGTH = 1u,
    MB_CPP_TABLE_CHECK_ADDR_OVERFLOW = 2u,
    MB_CPP_TABLE_CHECK_OVERLAP_OR_UNSORTED = 3u,
    MB_CPP_TABLE_CHECK_RULE_RANGE = 4u,
    MB_CPP_TABLE_CHECK_ACCESS_LEVEL = 5u,
    MB_CPP_TABLE_CHECK_VALIDATION_KIND = 6u,
    MB_CPP_TABLE_CHECK_NULL_CALLBACK = 7u
};

struct MbCppTableCheck {
    bool ok;
    uint8_t code;
    uint16_t index;

    constexpr MbCppTableCheck(bool okv = true,
                              uint8_t codev = MB_CPP_TABLE_CHECK_OK,
                              uint16_t indexv = 0u)
        : ok(okv), code(codev), index(indexv) {}
};

struct MbCppTableInfo {
    uint16_t count;
    uint16_t min_addr;
    uint16_t max_addr;
    MbCppTableCheck check;

    constexpr MbCppTableInfo(uint16_t countv = 0u,
                             uint16_t minv = 0u,
                             uint16_t maxv = 0u,
                             MbCppTableCheck checkv = MbCppTableCheck())
        : count(countv), min_addr(minv), max_addr(maxv), check(checkv) {}
};

static inline constexpr uint16_t mbCppRegLen(mb_reg_len_t lenv)
{
    return MB_REG_LEN_VALUE(lenv);
}

static inline constexpr uint16_t mbCppBitLen(mb_bit_len_t lenv)
{
    return MB_BIT_LEN_VALUE(lenv);
}

/* Keep the constexpr width identical to mbDataTypeDefaultWordCount, including
 * application types. Native object size is deliberately not used here. */
#define MB_CPP_USER_WORDS(symbol, id, native_type, member, words, to_wire, from_wire) \
    typev == MB_TYPE_##symbol ? (uint16_t)(words) :
static inline constexpr uint16_t mbCppRegScalarWords(uint8_t typev)
{
    return YAMBEX_USER_TYPES(MB_CPP_USER_WORDS)
           (typev == MB_TYPE_UINT8 || typev == MB_TYPE_INT8) ? 1u :
           (MB_LONGEST_TYPE_BYTES >= 2u &&
            (typev == MB_TYPE_UINT16 || typev == MB_TYPE_INT16)) ? 1u :
           (MB_LONGEST_TYPE_BYTES >= 4u &&
            (MB_TYPE_IS_UINT32_VALUE(typev) || MB_TYPE_IS_INT32_VALUE(typev) ||
             MB_TYPE_IS_FLOAT_VALUE(typev))) ? 2u :
           (MB_LONGEST_TYPE_BYTES >= 8u &&
            (MB_TYPE_IS_UINT64_VALUE(typev) || MB_TYPE_IS_INT64_VALUE(typev))) ? 4u : 0u;
}
#undef MB_CPP_USER_WORDS

static inline constexpr uint32_t mbCppEndAddr(uint16_t addr, uint16_t len)
{
    return len == 0u ? (uint32_t)addr : ((uint32_t)addr + (uint32_t)len - 1u);
}

static inline constexpr uint16_t mbCppMinU16(uint16_t a, uint16_t b)
{
    return a < b ? a : b;
}

static inline constexpr uint16_t mbCppMaxU16(uint16_t a, uint16_t b)
{
    return a > b ? a : b;
}

/* Split [begin,end) for logarithmic C++11 constexpr call depth. */
constexpr uint16_t mbCppMiddle(uint16_t begin, uint16_t end)
{
    return (uint16_t)(begin + (end - begin) / 2u);
}
constexpr MbCppTableCheck mbCppFirstError(MbCppTableCheck left, MbCppTableCheck right)
{
    return left.ok ? right : left;
}
constexpr uint16_t mbCppItemSpan(const MbHoldingRegItem& item) { return mbCppRegLen(item.len); }
constexpr uint16_t mbCppItemSpan(const MbInputRegItem& item) { return mbCppRegLen(item.len); }
constexpr uint16_t mbCppItemSpan(const MbCoilItem& item) { return mbCppBitLen(item.len); }
constexpr uint16_t mbCppItemSpan(const MbDiscreteInputItem& item) { return mbCppBitLen(item.len); }

template<typename T>
constexpr uint16_t mbCppItemEnd(const T& item)
{
    return (uint16_t)mbCppEndAddr(item.addr, mbCppItemSpan(item));
}
template<typename T>
constexpr uint16_t mbCppMinAt(const T* items, uint16_t begin, uint16_t end)
{
    return begin >= end ? 0u : end - begin == 1 ? items[begin].addr :
        mbCppMinU16(mbCppMinAt(items, begin, mbCppMiddle(begin, end)),
                    mbCppMinAt(items, mbCppMiddle(begin, end), end));
}
template<typename T>
constexpr uint16_t mbCppMaxAt(const T* items, uint16_t begin, uint16_t end)
{
    return begin >= end ? 0u : end - begin == 1 ? mbCppItemEnd(items[begin]) :
        mbCppMaxU16(mbCppMaxAt(items, begin, mbCppMiddle(begin, end)),
                    mbCppMaxAt(items, mbCppMiddle(begin, end), end));
}
template<typename T>
constexpr MbCppTableCheck mbCppCheckRow(const T& item, uint16_t index, uint16_t prev_end)
{
    return mbCppItemSpan(item) == 0u ? MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ZERO_LENGTH, index) :
           mbCppEndAddr(item.addr, mbCppItemSpan(item)) > 0xffffu ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ADDR_OVERFLOW, index) :
           index && item.addr <= prev_end ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_OVERLAP_OR_UNSORTED, index) : MbCppTableCheck();
}
template<typename T>
constexpr MbCppTableCheck mbCppCheckRows(const T* items, uint16_t begin, uint16_t end, uint16_t prev_end)
{
    return begin >= end ? MbCppTableCheck() :
           end - begin == 1 ? mbCppCheckRow(items[begin], begin, prev_end) :
           mbCppFirstError(mbCppCheckRows(items, begin, mbCppMiddle(begin, end), prev_end),
                           mbCppCheckRows(items, mbCppMiddle(begin, end), end,
                                          mbCppItemEnd(items[mbCppMiddle(begin, end) - 1u])));
}

constexpr uint16_t mbCppHoldingMinAt(const MbHoldingRegItem* items, uint16_t count, uint16_t i = 0u)
{
    return mbCppMinAt(items, i, count);
}

constexpr uint16_t mbCppInputMinAt(const MbInputRegItem* items, uint16_t count, uint16_t i = 0u)
{
    return mbCppMinAt(items, i, count);
}

constexpr uint16_t mbCppCoilMinAt(const MbCoilItem* items, uint16_t count, uint16_t i = 0u)
{
    return mbCppMinAt(items, i, count);
}

constexpr uint16_t mbCppDiscreteInputMinAt(const MbDiscreteInputItem* items, uint16_t count, uint16_t i = 0u)
{
    return mbCppMinAt(items, i, count);
}

constexpr uint16_t mbCppHoldingMaxAt(const MbHoldingRegItem* items, uint16_t count, uint16_t i = 0u)
{
    return mbCppMaxAt(items, i, count);
}

constexpr uint16_t mbCppInputMaxAt(const MbInputRegItem* items, uint16_t count, uint16_t i = 0u)
{
    return mbCppMaxAt(items, i, count);
}

constexpr uint16_t mbCppCoilMaxAt(const MbCoilItem* items, uint16_t count, uint16_t i = 0u)
{
    return mbCppMaxAt(items, i, count);
}

constexpr uint16_t mbCppDiscreteInputMaxAt(const MbDiscreteInputItem* items, uint16_t count, uint16_t i = 0u)
{
    return mbCppMaxAt(items, i, count);
}

constexpr MbCppTableCheck mbCppValidateHoldingItemsAt(const MbHoldingRegItem* items,
                                                      uint16_t n,
                                                      uint16_t i = 0u,
                                                      uint16_t prev_end = 0u)
{
    return mbCppCheckRows(items, i, n, prev_end);
}

constexpr MbCppTableCheck mbCppValidateInputItemsAt(const MbInputRegItem* items,
                                                    uint16_t n,
                                                    uint16_t i = 0u,
                                                    uint16_t prev_end = 0u)
{
    return mbCppCheckRows(items, i, n, prev_end);
}

constexpr MbCppTableCheck mbCppValidateCoilItemsAt(const MbCoilItem* items,
                                                   uint16_t n,
                                                   uint16_t i = 0u,
                                                   uint16_t prev_end = 0u)
{
    return mbCppCheckRows(items, i, n, prev_end);
}

constexpr MbCppTableCheck mbCppValidateDiscreteInputItemsAt(const MbDiscreteInputItem* items,
                                                            uint16_t n,
                                                            uint16_t i = 0u,
                                                            uint16_t prev_end = 0u)
{
    return mbCppCheckRows(items, i, n, prev_end);
}

template <uint16_t N>
constexpr MbCppTableInfo mbCppHoldingRegTableInfo(const MbHoldingRegItem (&items)[N])
{
    return MbCppTableInfo(N,
                          mbCppHoldingMinAt(items, N),
                          mbCppHoldingMaxAt(items, N),
                          mbCppValidateHoldingItemsAt(items, N));
}

template <uint16_t N>
constexpr MbCppTableInfo mbCppInputRegTableInfo(const MbInputRegItem (&items)[N])
{
    return MbCppTableInfo(N,
                          mbCppInputMinAt(items, N),
                          mbCppInputMaxAt(items, N),
                          mbCppValidateInputItemsAt(items, N));
}

template <uint16_t N>
constexpr MbCppTableInfo mbCppCoilTableInfo(const MbCoilItem (&items)[N])
{
    return MbCppTableInfo(N,
                          mbCppCoilMinAt(items, N),
                          mbCppCoilMaxAt(items, N),
                          mbCppValidateCoilItemsAt(items, N));
}

template <uint16_t N>
constexpr MbCppTableInfo mbCppDiscreteInputTableInfo(const MbDiscreteInputItem (&items)[N])
{
    return MbCppTableInfo(N,
                          mbCppDiscreteInputMinAt(items, N),
                          mbCppDiscreteInputMaxAt(items, N),
                          mbCppValidateDiscreteInputItemsAt(items, N));
}

/* next is the first uncovered address. It can reach 65536 after the last row. */
struct MbCppAccessCoverage {
    uint32_t next;
    MbCppTableCheck check;

    constexpr MbCppTableCheck result(uint16_t last, uint16_t exhausted) const
    {
        return !check.ok || next > last ? check :
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, exhausted);
    }
};

template<typename T>
constexpr MbCppAccessCoverage mbCppCoverRow(const T& item, uint16_t index, uint32_t next)
{
    return !mbCppItemSpan(item) || item.addr > next ?
               MbCppAccessCoverage{next, MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, index)} :
           mbCppEndAddr(item.addr, mbCppItemSpan(item)) < next ?
               MbCppAccessCoverage{next, MbCppTableCheck()} :
               MbCppAccessCoverage{mbCppEndAddr(item.addr, mbCppItemSpan(item)) + 1u, MbCppTableCheck()};
}

/* Pass the result of the left half to the right half. This preserves the first
 * gap and early completion while bounding constexpr call depth for long spans. */
template<typename T>
constexpr MbCppAccessCoverage mbCppCoverRows(const T* table, uint16_t begin, uint16_t end,
                                            uint16_t last, MbCppAccessCoverage coverage)
{
    return begin >= end || !coverage.check.ok || coverage.next > last ? coverage :
           end - begin == 1 ? mbCppCoverRow(table[begin], begin, coverage.next) :
           mbCppCoverRows(table, mbCppMiddle(begin, end), end, last,
               mbCppCoverRows(table, begin, mbCppMiddle(begin, end), last, coverage));
}

template<typename T>
constexpr MbCppTableCheck mbCppAccessSpanCovered(const T* table, uint16_t count,
                                                uint16_t first, uint16_t last, uint16_t begin)
{
    return mbCppCoverRows(table, begin, count, last, MbCppAccessCoverage{first, MbCppTableCheck()})
        .result(last, mbCppMaxU16(begin, count));
}

constexpr MbCppTableCheck mbCppRegAccessSpanCoveredAt(const MbHoldingRegItem* table,
                                                      uint16_t table_n,
                                                      uint16_t curr,
                                                      uint16_t end,
                                                      uint16_t i = 0u)
{
    return mbCppAccessSpanCovered(table, table_n, curr, end, i);
}

constexpr MbCppTableCheck mbCppRegAccessSpanCoveredAt(const MbInputRegItem* table,
                                                      uint16_t table_n,
                                                      uint16_t curr,
                                                      uint16_t end,
                                                      uint16_t i = 0u)
{
    return mbCppAccessSpanCovered(table, table_n, curr, end, i);
}

constexpr bool mbCppRegValidationCutsItem(const MbHoldingRegItem* table,
                                          uint16_t i,
                                          uint16_t overlap_start,
                                          uint16_t overlap_end)
{
    return mbCppRegScalarWords(table[i].type) > 0u ?
           (((overlap_start - table[i].addr) % mbCppRegScalarWords(table[i].type)) != 0u ||
            (((overlap_end - table[i].addr + 1u) % mbCppRegScalarWords(table[i].type)) != 0u)) :
           (overlap_start != table[i].addr ||
            overlap_end != (uint16_t)mbCppEndAddr(table[i].addr, mbCppRegLen(table[i].len)));
}

constexpr MbCppTableCheck mbCppRegValidationSpanValidAt(const MbHoldingRegItem* table,
                                                        uint16_t table_n,
                                                        uint16_t curr,
                                                        uint16_t end,
                                                        uint16_t i = 0u)
{
    return curr > end ? MbCppTableCheck() :
           i >= table_n ? MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           mbCppRegLen(table[i].len) == 0u ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           mbCppEndAddr(table[i].addr, mbCppRegLen(table[i].len)) < curr ?
               mbCppRegValidationSpanValidAt(table, table_n, curr, end, (uint16_t)(i + 1u)) :
           table[i].addr > curr ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           mbCppRegValidationCutsItem(table,
                                      i,
                                      curr,
                                      mbCppEndAddr(table[i].addr, mbCppRegLen(table[i].len)) < end ?
                                          (uint16_t)mbCppEndAddr(table[i].addr, mbCppRegLen(table[i].len)) :
                                          end) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           mbCppEndAddr(table[i].addr, mbCppRegLen(table[i].len)) >= end ?
               MbCppTableCheck() :
           mbCppRegValidationSpanValidAt(table,
                                         table_n,
                                         (uint16_t)(mbCppEndAddr(table[i].addr,
                                                                mbCppRegLen(table[i].len)) + 1u),
                                         end,
                                         (uint16_t)(i + 1u));
}

constexpr MbCppTableCheck mbCppValidateRegValidationRulesAt(const MbRegValidationRule* items,
                                                            uint16_t n,
                                                            const MbHoldingRegItem* table,
                                                            uint16_t table_n,
                                                            uint16_t i = 0u,
                                                            uint16_t prev_first = 0u)
{
    return i >= n ? MbCppTableCheck() :
           items[i].reg_count == 0u ? MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ZERO_LENGTH, i) :
           ((uint32_t)items[i].first_addr + (uint32_t)items[i].reg_count - 1u) > 0xFFFFu ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           (i > 0u && items[i].first_addr < prev_first) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_OVERLAP_OR_UNSORTED, i) :
           (MB_VALIDATION_KIND(items[i].validation) == MB_CHECK_NONE ||
            MB_VALIDATION_KIND(items[i].validation) > MB_CHECK_USER) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_VALIDATION_KIND, i) :
           (MB_VALIDATION_KIND(items[i].validation) == MB_CHECK_USER &&
            items[i].validation.payload.value_validator == 0) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_NULL_CALLBACK, i) :
           !mbCppRegValidationSpanValidAt(table,
                                          table_n,
                                          items[i].first_addr,
                                          (uint16_t)((uint32_t)items[i].first_addr +
                                                     (uint32_t)items[i].reg_count - 1u)).ok ?
               mbCppRegValidationSpanValidAt(table,
                                             table_n,
                                             items[i].first_addr,
                                             (uint16_t)((uint32_t)items[i].first_addr +
                                                        (uint32_t)items[i].reg_count - 1u)) :
           mbCppValidateRegValidationRulesAt(items,
                                             n,
                                             table,
                                             table_n,
                                             (uint16_t)(i + 1u),
                                             items[i].first_addr);
}

constexpr MbCppTableCheck mbCppValidateRegAccessRulesAt(const MbRegAccessRule* items,
                                                        uint16_t n,
                                                        const MbHoldingRegItem* table,
                                                        uint16_t table_n,
                                                        uint16_t i = 0u,
                                                        uint16_t prev_end = 0u)
{
    return i >= n ? MbCppTableCheck() :
           items[i].reg_count == 0u ? MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ZERO_LENGTH, i) :
           ((uint32_t)items[i].first_addr + (uint32_t)items[i].reg_count - 1u) > 0xFFFFu ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           (i > 0u && items[i].first_addr <= prev_end) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_OVERLAP_OR_UNSORTED, i) :
           (!MB_ACCESS_READ_LEVEL_IS_VALID(MB_REG_ACCESS_READ(items[i].access)) ||
            !MB_ACCESS_WRITE_LEVEL_IS_VALID(MB_REG_ACCESS_WRITE(items[i].access))) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ACCESS_LEVEL, i) :
           !mbCppRegAccessSpanCoveredAt(table,
                                        table_n,
                                        items[i].first_addr,
                                        (uint16_t)((uint32_t)items[i].first_addr +
                                                   (uint32_t)items[i].reg_count - 1u)).ok ?
               mbCppRegAccessSpanCoveredAt(table,
                                           table_n,
                                           items[i].first_addr,
                                           (uint16_t)((uint32_t)items[i].first_addr +
                                                      (uint32_t)items[i].reg_count - 1u)) :
           mbCppValidateRegAccessRulesAt(items,
                                         n,
                                         table,
                                         table_n,
                                         (uint16_t)(i + 1u),
                                         (uint16_t)((uint32_t)items[i].first_addr +
                                                    (uint32_t)items[i].reg_count - 1u));
}

constexpr MbCppTableCheck mbCppValidateRegAccessRulesAt(const MbRegAccessRule* items,
                                                        uint16_t n,
                                                        const MbInputRegItem* table,
                                                        uint16_t table_n,
                                                        uint16_t i = 0u,
                                                        uint16_t prev_end = 0u)
{
    return i >= n ? MbCppTableCheck() :
           items[i].reg_count == 0u ? MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ZERO_LENGTH, i) :
           ((uint32_t)items[i].first_addr + (uint32_t)items[i].reg_count - 1u) > 0xFFFFu ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           (i > 0u && items[i].first_addr <= prev_end) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_OVERLAP_OR_UNSORTED, i) :
           (!MB_ACCESS_READ_LEVEL_IS_VALID(MB_REG_ACCESS_READ(items[i].access)) ||
            !MB_ACCESS_WRITE_LEVEL_IS_VALID(MB_REG_ACCESS_WRITE(items[i].access))) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ACCESS_LEVEL, i) :
           !mbCppRegAccessSpanCoveredAt(table,
                                        table_n,
                                        items[i].first_addr,
                                        (uint16_t)((uint32_t)items[i].first_addr +
                                                   (uint32_t)items[i].reg_count - 1u)).ok ?
               mbCppRegAccessSpanCoveredAt(table,
                                           table_n,
                                           items[i].first_addr,
                                           (uint16_t)((uint32_t)items[i].first_addr +
                                                      (uint32_t)items[i].reg_count - 1u)) :
           mbCppValidateRegAccessRulesAt(items,
                                         n,
                                         table,
                                         table_n,
                                         (uint16_t)(i + 1u),
                                         (uint16_t)((uint32_t)items[i].first_addr +
                                                    (uint32_t)items[i].reg_count - 1u));
}

constexpr MbCppTableCheck mbCppBitAccessSpanCoveredAt(const MbCoilItem* table,
                                                      uint16_t table_n,
                                                      uint16_t curr,
                                                      uint16_t end,
                                                      uint16_t i = 0u)
{
    return mbCppAccessSpanCovered(table, table_n, curr, end, i);
}

constexpr MbCppTableCheck mbCppBitAccessSpanCoveredAt(const MbDiscreteInputItem* table,
                                                      uint16_t table_n,
                                                      uint16_t curr,
                                                      uint16_t end,
                                                      uint16_t i = 0u)
{
    return mbCppAccessSpanCovered(table, table_n, curr, end, i);
}

constexpr MbCppTableCheck mbCppValidateBitAccessRulesAt(const MbBitAccessRule* items,
                                                        uint16_t n,
                                                        const MbCoilItem* table,
                                                        uint16_t table_n,
                                                        uint16_t i = 0u,
                                                        uint16_t prev_end = 0u)
{
    return i >= n ? MbCppTableCheck() :
           items[i].bit_count == 0u ? MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ZERO_LENGTH, i) :
           ((uint32_t)items[i].first_addr + (uint32_t)items[i].bit_count - 1u) > 0xFFFFu ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           (i > 0u && items[i].first_addr <= prev_end) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_OVERLAP_OR_UNSORTED, i) :
           (!MB_ACCESS_READ_LEVEL_IS_VALID(MB_BIT_ACCESS_READ(items[i].access)) ||
            !MB_ACCESS_WRITE_LEVEL_IS_VALID(MB_BIT_ACCESS_WRITE(items[i].access))) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ACCESS_LEVEL, i) :
           !mbCppBitAccessSpanCoveredAt(table,
                                        table_n,
                                        items[i].first_addr,
                                        (uint16_t)((uint32_t)items[i].first_addr +
                                                   (uint32_t)items[i].bit_count - 1u)).ok ?
               mbCppBitAccessSpanCoveredAt(table,
                                           table_n,
                                           items[i].first_addr,
                                           (uint16_t)((uint32_t)items[i].first_addr +
                                                      (uint32_t)items[i].bit_count - 1u)) :
           mbCppValidateBitAccessRulesAt(items,
                                         n,
                                         table,
                                         table_n,
                                         (uint16_t)(i + 1u),
                                         (uint16_t)((uint32_t)items[i].first_addr +
                                                    (uint32_t)items[i].bit_count - 1u));
}

constexpr MbCppTableCheck mbCppValidateBitAccessRulesAt(const MbBitAccessRule* items,
                                                        uint16_t n,
                                                        const MbDiscreteInputItem* table,
                                                        uint16_t table_n,
                                                        uint16_t i = 0u,
                                                        uint16_t prev_end = 0u)
{
    return i >= n ? MbCppTableCheck() :
           items[i].bit_count == 0u ? MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ZERO_LENGTH, i) :
           ((uint32_t)items[i].first_addr + (uint32_t)items[i].bit_count - 1u) > 0xFFFFu ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           (i > 0u && items[i].first_addr <= prev_end) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_OVERLAP_OR_UNSORTED, i) :
           (!MB_ACCESS_READ_LEVEL_IS_VALID(MB_BIT_ACCESS_READ(items[i].access)) ||
            !MB_ACCESS_WRITE_LEVEL_IS_VALID(MB_BIT_ACCESS_WRITE(items[i].access))) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ACCESS_LEVEL, i) :
           !mbCppBitAccessSpanCoveredAt(table,
                                        table_n,
                                        items[i].first_addr,
                                        (uint16_t)((uint32_t)items[i].first_addr +
                                                   (uint32_t)items[i].bit_count - 1u)).ok ?
               mbCppBitAccessSpanCoveredAt(table,
                                           table_n,
                                           items[i].first_addr,
                                           (uint16_t)((uint32_t)items[i].first_addr +
                                                      (uint32_t)items[i].bit_count - 1u)) :
           mbCppValidateBitAccessRulesAt(items,
                                         n,
                                         table,
                                         table_n,
                                         (uint16_t)(i + 1u),
                                         (uint16_t)((uint32_t)items[i].first_addr +
                                                    (uint32_t)items[i].bit_count - 1u));
}

constexpr MbCppTableCheck mbCppValidateCoilValidationRulesAt(const MbCoilValidationRule* items,
                                                             uint16_t n,
                                                             const MbCoilItem* table,
                                                             uint16_t table_n,
                                                             uint16_t i = 0u,
                                                             uint16_t prev_first = 0u)
{
    return i >= n ? MbCppTableCheck() :
           items[i].bit_count == 0u ? MbCppTableCheck(false, MB_CPP_TABLE_CHECK_ZERO_LENGTH, i) :
           (items[i].kind == (uint8_t)MB_COIL_VALIDATION_VALUE && items[i].validate.value == 0) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_NULL_CALLBACK, i) :
           (items[i].kind == (uint8_t)MB_COIL_VALIDATION_USER && items[i].validate.user == 0) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_NULL_CALLBACK, i) :
           (items[i].kind == (uint8_t)MB_COIL_VALIDATION_MASK && items[i].bit_count > 64u) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           (items[i].kind != (uint8_t)MB_COIL_VALIDATION_VALUE &&
            items[i].kind != (uint8_t)MB_COIL_VALIDATION_USER &&
            items[i].kind != (uint8_t)MB_COIL_VALIDATION_MASK) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_VALIDATION_KIND, i) :
           ((uint32_t)items[i].first_addr + (uint32_t)items[i].bit_count - 1u) > 0xFFFFu ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_RULE_RANGE, i) :
           (i > 0u && items[i].first_addr < prev_first) ?
               MbCppTableCheck(false, MB_CPP_TABLE_CHECK_OVERLAP_OR_UNSORTED, i) :
           !mbCppBitAccessSpanCoveredAt(table,
                                        table_n,
                                        items[i].first_addr,
                                        (uint16_t)((uint32_t)items[i].first_addr +
                                                   (uint32_t)items[i].bit_count - 1u)).ok ?
               mbCppBitAccessSpanCoveredAt(table,
                                           table_n,
                                           items[i].first_addr,
                                           (uint16_t)((uint32_t)items[i].first_addr +
                                                      (uint32_t)items[i].bit_count - 1u)) :
           mbCppValidateCoilValidationRulesAt(items,
                                              n,
                                              table,
                                              table_n,
                                              (uint16_t)(i + 1u),
                                              items[i].first_addr);
}

template <uint16_t RuleN, uint16_t TableN>
constexpr MbCppTableCheck mbCppValidateRegValidationRules(const MbRegValidationRule (&items)[RuleN],
                                                          const MbHoldingRegItem (&table)[TableN])
{
    return mbCppValidateRegValidationRulesAt(items, RuleN, table, TableN);
}

template <uint16_t RuleN, uint16_t TableN>
constexpr MbCppTableCheck mbCppValidateRegAccessRules(const MbRegAccessRule (&items)[RuleN],
                                                      const MbHoldingRegItem (&table)[TableN])
{
    return mbCppValidateRegAccessRulesAt(items, RuleN, table, TableN);
}

template <uint16_t RuleN, uint16_t TableN>
constexpr MbCppTableCheck mbCppValidateRegAccessRules(const MbRegAccessRule (&items)[RuleN],
                                                      const MbInputRegItem (&table)[TableN])
{
    return mbCppValidateRegAccessRulesAt(items, RuleN, table, TableN);
}

template <uint16_t RuleN, uint16_t TableN>
constexpr MbCppTableCheck mbCppValidateBitAccessRules(const MbBitAccessRule (&items)[RuleN],
                                                      const MbCoilItem (&table)[TableN])
{
    return mbCppValidateBitAccessRulesAt(items, RuleN, table, TableN);
}

template <uint16_t RuleN, uint16_t TableN>
constexpr MbCppTableCheck mbCppValidateBitAccessRules(const MbBitAccessRule (&items)[RuleN],
                                                      const MbDiscreteInputItem (&table)[TableN])
{
    return mbCppValidateBitAccessRulesAt(items, RuleN, table, TableN);
}

template <uint16_t RuleN, uint16_t TableN>
constexpr MbCppTableCheck mbCppValidateCoilValidationRules(const MbCoilValidationRule (&items)[RuleN],
                                                           const MbCoilItem (&table)[TableN])
{
    return mbCppValidateCoilValidationRulesAt(items, RuleN, table, TableN);
}
#endif /* (!MB_ON_AVR) || defined(MB_TABLE_IN_RAM) */
#endif

#endif /* MB_REGISTER_MAP_H */
