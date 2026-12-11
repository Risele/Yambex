/**
 * @file mb_register_item.h
 * @brief Register descriptor structure and initializer macro.
 *
 * Access metadata lives in separate range-rule tables. When
 * MB_USE_PACKED_TABLE is enabled, holding-register write-full policy is packed
 * into the high bit of MbHoldingRegItem.len and rule metadata uses compact
 * scalar fields. When disabled, metadata is stored in explicit fields.
 */

#ifndef MB_REGISTER_ITEM_H
#define MB_REGISTER_ITEM_H

/* Forward includes */
#include "mb_data_types.h"
#include "mb_access_level.h"

#if defined(MB_EXTENDED_DESCRIPTOR_ROWS)
typedef uint16_t mb_reg_len_t;
#if defined(MB_USE_PACKED_TABLE)
  #define MB_REG_LEN_MASK        0x7FFFu
  #define MB_REG_WRITE_FULL_FLAG 0x8000u
#else
  #define MB_REG_LEN_MASK        0xFFFFu
  #define MB_REG_WRITE_FULL_FLAG 0u
#endif
#else
typedef uint8_t mb_reg_len_t;
#if defined(MB_USE_PACKED_TABLE)
  #define MB_REG_LEN_MASK        0x7Fu
  #define MB_REG_WRITE_FULL_FLAG 0x80u
#else
  #define MB_REG_LEN_MASK        0xFFu
  #define MB_REG_WRITE_FULL_FLAG 0u
#endif
#endif

#define MB_REG_LEN_MAX ((uint16_t)MB_REG_LEN_MASK)
#define MB_REG_LEN_CHECKED(lenv) \
    ((uint16_t)((uint16_t)(lenv) + \
        (uint16_t)(0u * sizeof(char[((uint32_t)(lenv) <= (uint32_t)MB_REG_LEN_MAX) ? 1 : -1]))))
#if defined(MB_USE_PACKED_TABLE)
  #define MB_REG_PACK_LEN(lenv, wfullv) \
      ((mb_reg_len_t)(((uint16_t)(lenv) & MB_REG_LEN_MASK) | \
                      ((wfullv) ? MB_REG_WRITE_FULL_FLAG : 0u)))
  #define MB_REG_WRITE_FULL_VALUE(lenv) \
      ((uint8_t)(((lenv) & MB_REG_WRITE_FULL_FLAG) ? 1u : 0u))
#else
  #define MB_REG_PACK_LEN(lenv, wfullv) \
      ((mb_reg_len_t)((uint16_t)(lenv) & MB_REG_LEN_MASK))
  #define MB_REG_WRITE_FULL_VALUE(lenv) \
      ((uint8_t)0u)
#endif
#define MB_REG_LEN_VALUE(lenv) \
    ((uint16_t)((lenv) & MB_REG_LEN_MASK))

#define MB_REG_TYPE_WORDS(typev) \
    ((uint16_t)((((typev) == MB_TYPE_UINT8) || ((typev) == MB_TYPE_UINT16) || \
                 ((typev) == MB_TYPE_INT8)  || ((typev) == MB_TYPE_INT16)) ? 1u : \
                ((MB_TYPE_IS_UINT32_VALUE(typev) || MB_TYPE_IS_INT32_VALUE(typev) || \
                  MB_TYPE_IS_FLOAT_VALUE(typev)) ? 2u : \
                ((MB_TYPE_IS_UINT64_VALUE(typev) || MB_TYPE_IS_INT64_VALUE(typev)) ? 4u : 0u))))

#define MB_ARRAY_ELEMS(arrayv) \
    ((uint16_t)(sizeof(arrayv) / sizeof((arrayv)[0])))

#define MB_REG_ARRAY_WORD_LEN(typev, countv) \
    ((uint16_t)((uint16_t)(countv) * MB_REG_TYPE_WORDS((typev))))

#define MB_REG_ARRAY_WORD_LEN_CHECKED(typev, arrayv, firstv, countv) \
    ((uint16_t)(MB_REG_ARRAY_WORD_LEN((typev), (countv)) + \
        (uint16_t)(0u * sizeof(char[(MB_REG_TYPE_WORDS((typev)) > 0u) ? 1 : -1])) + \
        (uint16_t)(0u * sizeof(char[(((uint32_t)(countv) * (uint32_t)MB_REG_TYPE_WORDS((typev))) <= (uint32_t)MB_REG_LEN_MAX) ? 1 : -1])) + \
        (uint16_t)(0u * sizeof(char[(((uint16_t)(firstv) + (uint16_t)(countv)) <= MB_ARRAY_ELEMS(arrayv)) ? 1 : -1]))))

/* Requires an actual byte array, not a pointer. Extra capacity is allowed. */
#define MB_REG_STRING_BUFFER_LEN_CHECKED(wordsv, bufferv) \
    ((uint16_t)(MB_REG_LEN_CHECKED(wordsv) + \
        (uint16_t)(0u * sizeof(char[(sizeof((bufferv)[0]) == 1u) ? 1 : -1])) + \
        (uint16_t)(0u * sizeof(char[(sizeof(bufferv) >= ((uint32_t)(wordsv) * 2u)) ? 1 : -1]))))

#if defined(MB_FEATURE_REG_CALLBACKS)
  #define MB_HREG_CALLBACK_FIELDS \
    MbGetter get; \
    MbSetter set;
  #define MB_HREG_CALLBACK_INIT(getv, setv) , (getv), (setv)
  #define MB_IREG_CALLBACK_FIELDS \
    MbGetter get;
  #define MB_IREG_CALLBACK_INIT(getv) , (getv)
#else
  #define MB_HREG_CALLBACK_FIELDS
  #define MB_HREG_CALLBACK_INIT(getv, setv)
  #define MB_IREG_CALLBACK_FIELDS
  #define MB_IREG_CALLBACK_INIT(getv)
#endif

/* ========================================================================
 * SECTION 0: Setter/Getter Return Codes
 * ======================================================================== */

/**
 * Standard return codes for MbGetter, MbSetter, MbBitGetter, and MbBitSetter callbacks.
 * All getter and setter implementations must adhere to these conventions.
 */

/** @brief Callback completed successfully (getter read value, setter validated/applied it). */
#define MB_GETTER_OK     0
/** @brief Callback completed successfully. */
#define MB_SETTER_OK     0

/**
 * @brief Explicit Modbus exception-oriented setter failure codes.
 *
 * Returning one of these values lets a setter request a specific Modbus
 * exception in the response instead of relying on the global
 * MB_SETTER_VALIDATION_ERROR_CODE fallback.
 *
 * Generic nonzero returns continue to map to MB_SETTER_VALIDATION_ERROR_CODE.
 */
#define MB_SETTER_EXC_ILLEGAL_DATA_VALUE     0x03
#define MB_SETTER_EXC_SLAVE_DEVICE_FAILURE   0x04

/**
 * @brief Explicit exception codes for register validation rules.
 *
 * VREG_* validation rules default to MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE.
 * Use *_EXC(...) variants to request
 * MB_VALIDATION_EXC_SLAVE_DEVICE_FAILURE when needed.
 */
#define MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE   0x03u
#define MB_VALIDATION_EXC_SLAVE_DEVICE_FAILURE 0x04u

/**
 * @brief Callback encountered an error.
 *
 * Use this code to indicate:
 *  - Value failed validation (range check, format check, etc.)
 *  - Value cannot be applied to storage/hardware (I/O error, hardware busy, etc.)
 *  - Business logic constraint violation
 *
 * When returned during MB_WRITE_POLICY_PREVALIDATE Phase 1 (is_validation_pass=1):
 *   - Error is deferred until all items are checked
 *   - Phase 2 (is_validation_pass=0) will NOT be called for this item
 *
 * Return codes:
 *   - Return 0 (MB_SETTER_OK, MB_GETTER_OK) for success
 *   - Return nonzero (typically MB_SETTER_ERROR) for failure
 */
#define MB_SETTER_ERROR  1
#define MB_GETTER_ERROR  1

/* ========================================================================
 * SECTION 1: Validation Descriptors
 * ======================================================================== */

typedef enum {
    MB_CHECK_NONE = 0,
    MB_CHECK_RANGE = 1,
    MB_CHECK_LIST = 2,
    MB_CHECK_MASK = 3,
    MB_CHECK_USER = 4
} MbValidationCheckType;

/**
 * Optional validation descriptor used by one register validation rule.
 *
 * RANGE:
 *   - signed/unsigned/float bounds are stored in a union
 *   - use the typed VREG_RANGE_S/U/F macros for the target register type
 *
 * LIST:
 *   - list.values points to a contiguous array of allowed native payloads
 *   - list.count is the number of entries in that array
 *   - list.item_size is the size in bytes of one entry
 *
 * MASK:
 *   - mask is the set of allowed bits
 *   - validation passes only if value contains no bits outside the mask
 */
#if defined(__cplusplus)
  #define MB_CPP_CONSTEXPR constexpr
#else
  #define MB_CPP_CONSTEXPR
#endif

typedef struct MbValidationRangeS {
    int64_t minv;
    int64_t maxv;
#if defined(__cplusplus)
    MB_CPP_CONSTEXPR MbValidationRangeS() : minv(0), maxv(0) {}
    MB_CPP_CONSTEXPR MbValidationRangeS(int64_t minv, int64_t maxv) : minv(minv), maxv(maxv) {}
#endif
} MbValidationRangeS;

typedef struct MbValidationRangeU {
    uint64_t minv;
    uint64_t maxv;
#if defined(__cplusplus)
    MB_CPP_CONSTEXPR MbValidationRangeU() : minv(0u), maxv(0u) {}
    MB_CPP_CONSTEXPR MbValidationRangeU(uint64_t minv, uint64_t maxv) : minv(minv), maxv(maxv) {}
#endif
} MbValidationRangeU;

typedef struct MbValidationRangeF {
    float minv;
    float maxv;
#if defined(__cplusplus)
    MB_CPP_CONSTEXPR MbValidationRangeF() : minv(0.0f), maxv(0.0f) {}
    MB_CPP_CONSTEXPR MbValidationRangeF(float minv, float maxv) : minv(minv), maxv(maxv) {}
#endif
} MbValidationRangeF;

typedef union MbValidationRange {
    MbValidationRangeS s;
    MbValidationRangeU u;
    MbValidationRangeF f;
#if defined(__cplusplus)
    MB_CPP_CONSTEXPR MbValidationRange() : u() {}
    MB_CPP_CONSTEXPR MbValidationRange(MbValidationRangeS value) : s(value) {}
    MB_CPP_CONSTEXPR MbValidationRange(MbValidationRangeU value) : u(value) {}
    MB_CPP_CONSTEXPR MbValidationRange(MbValidationRangeF value) : f(value) {}
#endif
} MbValidationRange;

typedef struct {
    const void* values;
    uint16_t count;
    uint16_t item_size;
} MbValidationList;

typedef struct MbRegValidationContext {
    uint16_t descriptor_addr;
    uint16_t item_addr;
    uint16_t offset;
    uint8_t type;
    uint16_t word_count;
    const MbValue* value;
    void* user_ctx;
} MbRegValidationContext;

typedef int (*MbRegValueValidator)(const MbRegValidationContext* ctx);

typedef union MbValidationPayload {
    MbValidationRange range;
    const MbValidationList* list;
    uint64_t mask;
    MbRegValueValidator value_validator;
#if defined(__cplusplus)
    MB_CPP_CONSTEXPR MbValidationPayload() : mask(0u) {}
    MB_CPP_CONSTEXPR MbValidationPayload(MbValidationRange value) : range(value) {}
    MB_CPP_CONSTEXPR MbValidationPayload(const MbValidationList* value) : list(value) {}
    MB_CPP_CONSTEXPR MbValidationPayload(uint64_t value) : mask(value) {}
    MB_CPP_CONSTEXPR MbValidationPayload(MbRegValueValidator value) : value_validator(value) {}
#endif
} MbValidationPayload;

#if defined(__cplusplus)
static inline MB_CPP_CONSTEXPR MbValidationPayload mbValidationPayloadRangeS(int64_t minv, int64_t maxv)
{
    return MbValidationPayload(MbValidationRange(MbValidationRangeS(minv, maxv)));
}

static inline MB_CPP_CONSTEXPR MbValidationPayload mbValidationPayloadRangeU(uint64_t minv, uint64_t maxv)
{
    return MbValidationPayload(MbValidationRange(MbValidationRangeU(minv, maxv)));
}

static inline MB_CPP_CONSTEXPR MbValidationPayload mbValidationPayloadRangeF(float minv, float maxv)
{
    return MbValidationPayload(MbValidationRange(MbValidationRangeF(minv, maxv)));
}

static inline MB_CPP_CONSTEXPR MbValidationPayload mbValidationPayloadList(const MbValidationList* listv)
{
    return MbValidationPayload(listv);
}

static inline MB_CPP_CONSTEXPR MbValidationPayload mbValidationPayloadMask(uint64_t maskv)
{
    return MbValidationPayload(maskv);
}

static inline MB_CPP_CONSTEXPR MbValidationPayload mbValidationPayloadUser(MbRegValueValidator validatorv)
{
    return MbValidationPayload(validatorv);
}
#endif

#define MB_VALIDATION_KIND_MASK       0x07u
#define MB_VALIDATION_EXC_04_FLAG     0x20u
#define MB_VALIDATION_RANGE_MINV_OPEN_FLAG 0x08u
#define MB_VALIDATION_RANGE_MAXV_OPEN_FLAG 0x10u

#define MB_RANGE_CC 0u
#define MB_RANGE_CO MB_VALIDATION_RANGE_MAXV_OPEN_FLAG
#define MB_RANGE_OC MB_VALIDATION_RANGE_MINV_OPEN_FLAG
#define MB_RANGE_OO (MB_VALIDATION_RANGE_MINV_OPEN_FLAG | MB_VALIDATION_RANGE_MAXV_OPEN_FLAG)

#if defined(MB_USE_PACKED_TABLE)
typedef uint8_t mb_validation_meta_t;
#define MB_VALIDATION_META_FLAGS(kindv, errorv, flagsv) \
    ((mb_validation_meta_t)(((uint8_t)(kindv) & MB_VALIDATION_KIND_MASK) | \
                            ((uint8_t)(flagsv) & (MB_VALIDATION_RANGE_MINV_OPEN_FLAG | MB_VALIDATION_RANGE_MAXV_OPEN_FLAG)) | \
                            (((uint8_t)(errorv) == MB_VALIDATION_EXC_SLAVE_DEVICE_FAILURE) ? MB_VALIDATION_EXC_04_FLAG : 0u)))
#else
typedef struct MbValidationMeta {
    uint8_t kind;
    uint8_t error;
    uint8_t range_flags;
#if defined(__cplusplus)
    MB_CPP_CONSTEXPR MbValidationMeta() : kind(0u), error(0u), range_flags(0u) {}
    MB_CPP_CONSTEXPR MbValidationMeta(uint8_t kindv, uint8_t errorv, uint8_t flagsv)
        : kind(kindv), error(errorv), range_flags(flagsv) {}
#endif
} mb_validation_meta_t;
#if defined(__cplusplus)
static inline MB_CPP_CONSTEXPR mb_validation_meta_t mbValidationMeta(uint8_t kindv,
                                                                     uint8_t errorv,
                                                                     uint8_t flagsv)
{
    return mb_validation_meta_t((uint8_t)(kindv & MB_VALIDATION_KIND_MASK),
                                errorv,
                                (uint8_t)(flagsv & (MB_VALIDATION_RANGE_MINV_OPEN_FLAG |
                                                    MB_VALIDATION_RANGE_MAXV_OPEN_FLAG)));
}
#define MB_VALIDATION_META_FLAGS(kindv, errorv, flagsv) \
    mbValidationMeta((uint8_t)(kindv), (uint8_t)(errorv), (uint8_t)(flagsv))
#else
#define MB_VALIDATION_META_FLAGS(kindv, errorv, flagsv) \
    { \
        (uint8_t)((kindv) & MB_VALIDATION_KIND_MASK), \
        (uint8_t)(errorv), \
        (uint8_t)((flagsv) & (MB_VALIDATION_RANGE_MINV_OPEN_FLAG | MB_VALIDATION_RANGE_MAXV_OPEN_FLAG)) \
    }
#endif
#endif

typedef struct MbValidationCheck {
    mb_validation_meta_t meta;
    MbValidationPayload payload;
#if defined(__cplusplus)
    MB_CPP_CONSTEXPR MbValidationCheck() : meta(), payload() {}
    MB_CPP_CONSTEXPR MbValidationCheck(mb_validation_meta_t metav, MbValidationPayload payloadv)
        : meta(metav), payload(payloadv) {}
#endif
} MbValidationCheck;

typedef struct {
    uint16_t first_addr;
    uint16_t reg_count;
    MbValidationCheck validation;
} MbRegValidationRule;

#if defined(MB_USE_PACKED_TABLE)
typedef uint8_t mb_reg_access_t;
#else
typedef struct MbRegAccess {
    MbAccessLevel read;
    MbAccessLevel write;
#if defined(__cplusplus)
    MB_CPP_CONSTEXPR MbRegAccess() : read(0u), write(0u) {}
    MB_CPP_CONSTEXPR MbRegAccess(MbAccessLevel readv, MbAccessLevel writev)
        : read(readv), write(writev) {}
#endif
} mb_reg_access_t;
#endif

typedef struct {
    uint16_t first_addr;
    uint16_t reg_count;
    mb_reg_access_t access;
} MbRegAccessRule;

#define MB_VALIDATION_META(kindv, errorv) \
    MB_VALIDATION_META_FLAGS((kindv), (errorv), 0u)

#if defined(MB_USE_PACKED_TABLE)
#define MB_VALIDATION_KIND(validationv) \
    ((uint8_t)((validationv).meta & MB_VALIDATION_KIND_MASK))

#define MB_VALIDATION_ERROR(validationv) \
    ((uint8_t)(((validationv).meta & MB_VALIDATION_EXC_04_FLAG) ? \
        MB_VALIDATION_EXC_SLAVE_DEVICE_FAILURE : MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE))

#define MB_VALIDATION_RANGE_MINV_OPEN(validationv) \
    ((uint8_t)(((validationv).meta & MB_VALIDATION_RANGE_MINV_OPEN_FLAG) ? 1u : 0u))

#define MB_VALIDATION_RANGE_MAXV_OPEN(validationv) \
    ((uint8_t)(((validationv).meta & MB_VALIDATION_RANGE_MAXV_OPEN_FLAG) ? 1u : 0u))
#else
#define MB_VALIDATION_KIND(validationv) \
    ((uint8_t)((validationv).meta.kind & MB_VALIDATION_KIND_MASK))

#define MB_VALIDATION_ERROR(validationv) \
    ((uint8_t)((validationv).meta.error))

#define MB_VALIDATION_RANGE_MINV_OPEN(validationv) \
    ((uint8_t)(((validationv).meta.range_flags & MB_VALIDATION_RANGE_MINV_OPEN_FLAG) ? 1u : 0u))

#define MB_VALIDATION_RANGE_MAXV_OPEN(validationv) \
    ((uint8_t)(((validationv).meta.range_flags & MB_VALIDATION_RANGE_MAXV_OPEN_FLAG) ? 1u : 0u))
#endif

#define MB_VALIDATION_RANGE_S_INIT(minv, maxv) \
    { .s = { (int64_t)(minv), (int64_t)(maxv) } }

#define MB_VALIDATION_RANGE_U_INIT(minv, maxv) \
    { .u = { (uint64_t)(minv), (uint64_t)(maxv) } }

#define MB_VALIDATION_RANGE_F_INIT(minv, maxv) \
    { .f = { (float)(minv), (float)(maxv) } }

#define MB_VALIDATION_LIST_INIT(valuesv, countv, item_sizev) \
    { \
        (const void*)(valuesv), \
        (uint16_t)(countv), \
        (uint16_t)(item_sizev) \
    }

#if defined(__cplusplus)
  #define MB_VALIDATION_LITERAL_FLAGS(kindv, errorv, flagsv, payloadv) \
    (MbValidationCheck{ MB_VALIDATION_META_FLAGS((kindv), (errorv), (flagsv)), payloadv })
#else
  #define MB_VALIDATION_LITERAL_FLAGS(kindv, errorv, flagsv, payloadv) \
    ((MbValidationCheck){ MB_VALIDATION_META_FLAGS((kindv), (errorv), (flagsv)), payloadv })
#endif

#define MB_VALIDATION_LITERAL(kindv, errorv, payloadv) \
    MB_VALIDATION_LITERAL_FLAGS((kindv), (errorv), 0u, payloadv)

#if defined(__cplusplus)
  #define MB_VALIDATION_PAYLOAD_RANGE_S(minv, maxv) \
      mbValidationPayloadRangeS((int64_t)(minv), (int64_t)(maxv))
  #define MB_VALIDATION_PAYLOAD_RANGE_U(minv, maxv) \
      mbValidationPayloadRangeU((uint64_t)(minv), (uint64_t)(maxv))
  #define MB_VALIDATION_PAYLOAD_RANGE_F(minv, maxv) \
      mbValidationPayloadRangeF((float)(minv), (float)(maxv))
  #define MB_VALIDATION_PAYLOAD_LIST(listptrv) \
      mbValidationPayloadList((const MbValidationList*)(listptrv))
  #define MB_VALIDATION_PAYLOAD_MASK(maskv) \
      mbValidationPayloadMask((uint64_t)(maskv))
  #define MB_VALIDATION_PAYLOAD_USER(validatorv) \
      mbValidationPayloadUser((MbRegValueValidator)(validatorv))
  #define MB_VALIDATION_PAYLOAD_ZERO \
      mbValidationPayloadMask(0u)
#else
  #define MB_VALIDATION_PAYLOAD_RANGE_S(minv, maxv) \
      { .range = MB_VALIDATION_RANGE_S_INIT((minv), (maxv)) }
  #define MB_VALIDATION_PAYLOAD_RANGE_U(minv, maxv) \
      { .range = MB_VALIDATION_RANGE_U_INIT((minv), (maxv)) }
  #define MB_VALIDATION_PAYLOAD_RANGE_F(minv, maxv) \
      { .range = MB_VALIDATION_RANGE_F_INIT((minv), (maxv)) }
  #define MB_VALIDATION_PAYLOAD_LIST(listptrv) \
      { .list = (const MbValidationList*)(listptrv) }
  #define MB_VALIDATION_PAYLOAD_MASK(maskv) \
      { .mask = (uint64_t)(maskv) }
  #define MB_VALIDATION_PAYLOAD_USER(validatorv) \
      { .value_validator = (MbRegValueValidator)(validatorv) }
  #define MB_VALIDATION_PAYLOAD_ZERO \
      { .mask = 0u }
#endif

#define MB_NO_VALIDATION \
    MB_VALIDATION_LITERAL(MB_CHECK_NONE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_VALIDATION_PAYLOAD_ZERO)

#define VCHECK_RANGE_S_MODE(minv, maxv, modev) \
    MB_VALIDATION_LITERAL_FLAGS(MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, (modev), MB_VALIDATION_PAYLOAD_RANGE_S((minv), (maxv)))
#define VCHECK_RANGE_S_MODE_EXC(minv, maxv, modev, errorv) \
    MB_VALIDATION_LITERAL_FLAGS(MB_CHECK_RANGE, (errorv), (modev), MB_VALIDATION_PAYLOAD_RANGE_S((minv), (maxv)))
#define VCHECK_RANGE_U_MODE(minv, maxv, modev) \
    MB_VALIDATION_LITERAL_FLAGS(MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, (modev), MB_VALIDATION_PAYLOAD_RANGE_U((minv), (maxv)))
#define VCHECK_RANGE_U_MODE_EXC(minv, maxv, modev, errorv) \
    MB_VALIDATION_LITERAL_FLAGS(MB_CHECK_RANGE, (errorv), (modev), MB_VALIDATION_PAYLOAD_RANGE_U((minv), (maxv)))
#define VCHECK_RANGE_F_MODE(minv, maxv, modev) \
    MB_VALIDATION_LITERAL_FLAGS(MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, (modev), MB_VALIDATION_PAYLOAD_RANGE_F((minv), (maxv)))
#define VCHECK_RANGE_F_MODE_EXC(minv, maxv, modev, errorv) \
    MB_VALIDATION_LITERAL_FLAGS(MB_CHECK_RANGE, (errorv), (modev), MB_VALIDATION_PAYLOAD_RANGE_F((minv), (maxv)))

#define VCHECK_RANGE_S_CC(minv, maxv) VCHECK_RANGE_S_MODE((minv), (maxv), MB_RANGE_CC)
#define VCHECK_RANGE_S_CO(minv, maxv) VCHECK_RANGE_S_MODE((minv), (maxv), MB_RANGE_CO)
#define VCHECK_RANGE_S_OC(minv, maxv) VCHECK_RANGE_S_MODE((minv), (maxv), MB_RANGE_OC)
#define VCHECK_RANGE_S_OO(minv, maxv) VCHECK_RANGE_S_MODE((minv), (maxv), MB_RANGE_OO)
#define VCHECK_RANGE_S_CC_EXC(minv, maxv, errorv) VCHECK_RANGE_S_MODE_EXC((minv), (maxv), MB_RANGE_CC, (errorv))
#define VCHECK_RANGE_S_CO_EXC(minv, maxv, errorv) VCHECK_RANGE_S_MODE_EXC((minv), (maxv), MB_RANGE_CO, (errorv))
#define VCHECK_RANGE_S_OC_EXC(minv, maxv, errorv) VCHECK_RANGE_S_MODE_EXC((minv), (maxv), MB_RANGE_OC, (errorv))
#define VCHECK_RANGE_S_OO_EXC(minv, maxv, errorv) VCHECK_RANGE_S_MODE_EXC((minv), (maxv), MB_RANGE_OO, (errorv))

#define VCHECK_RANGE_U_CC(minv, maxv) VCHECK_RANGE_U_MODE((minv), (maxv), MB_RANGE_CC)
#define VCHECK_RANGE_U_CO(minv, maxv) VCHECK_RANGE_U_MODE((minv), (maxv), MB_RANGE_CO)
#define VCHECK_RANGE_U_OC(minv, maxv) VCHECK_RANGE_U_MODE((minv), (maxv), MB_RANGE_OC)
#define VCHECK_RANGE_U_OO(minv, maxv) VCHECK_RANGE_U_MODE((minv), (maxv), MB_RANGE_OO)
#define VCHECK_RANGE_U_CC_EXC(minv, maxv, errorv) VCHECK_RANGE_U_MODE_EXC((minv), (maxv), MB_RANGE_CC, (errorv))
#define VCHECK_RANGE_U_CO_EXC(minv, maxv, errorv) VCHECK_RANGE_U_MODE_EXC((minv), (maxv), MB_RANGE_CO, (errorv))
#define VCHECK_RANGE_U_OC_EXC(minv, maxv, errorv) VCHECK_RANGE_U_MODE_EXC((minv), (maxv), MB_RANGE_OC, (errorv))
#define VCHECK_RANGE_U_OO_EXC(minv, maxv, errorv) VCHECK_RANGE_U_MODE_EXC((minv), (maxv), MB_RANGE_OO, (errorv))

#define VCHECK_RANGE_F_CC(minv, maxv) VCHECK_RANGE_F_MODE((minv), (maxv), MB_RANGE_CC)
#define VCHECK_RANGE_F_CO(minv, maxv) VCHECK_RANGE_F_MODE((minv), (maxv), MB_RANGE_CO)
#define VCHECK_RANGE_F_OC(minv, maxv) VCHECK_RANGE_F_MODE((minv), (maxv), MB_RANGE_OC)
#define VCHECK_RANGE_F_OO(minv, maxv) VCHECK_RANGE_F_MODE((minv), (maxv), MB_RANGE_OO)
#define VCHECK_RANGE_F_CC_EXC(minv, maxv, errorv) VCHECK_RANGE_F_MODE_EXC((minv), (maxv), MB_RANGE_CC, (errorv))
#define VCHECK_RANGE_F_CO_EXC(minv, maxv, errorv) VCHECK_RANGE_F_MODE_EXC((minv), (maxv), MB_RANGE_CO, (errorv))
#define VCHECK_RANGE_F_OC_EXC(minv, maxv, errorv) VCHECK_RANGE_F_MODE_EXC((minv), (maxv), MB_RANGE_OC, (errorv))
#define VCHECK_RANGE_F_OO_EXC(minv, maxv, errorv) VCHECK_RANGE_F_MODE_EXC((minv), (maxv), MB_RANGE_OO, (errorv))

#define VCHECK_RANGE_S(minv, maxv) VCHECK_RANGE_S_CC((minv), (maxv))
#define VCHECK_RANGE_S_EXC(minv, maxv, errorv) VCHECK_RANGE_S_CC_EXC((minv), (maxv), (errorv))
#define VCHECK_RANGE_U(minv, maxv) VCHECK_RANGE_U_CC((minv), (maxv))
#define VCHECK_RANGE_U_EXC(minv, maxv, errorv) VCHECK_RANGE_U_CC_EXC((minv), (maxv), (errorv))
#define VCHECK_RANGE_F(minv, maxv) VCHECK_RANGE_F_CC((minv), (maxv))
#define VCHECK_RANGE_F_EXC(minv, maxv, errorv) VCHECK_RANGE_F_CC_EXC((minv), (maxv), (errorv))
#define VCHECK_LIST_REF(listptrv) \
    MB_VALIDATION_LITERAL(MB_CHECK_LIST, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_VALIDATION_PAYLOAD_LIST((listptrv)))
#define VCHECK_LIST_REF_EXC(listptrv, errorv) \
    MB_VALIDATION_LITERAL(MB_CHECK_LIST, (errorv), MB_VALIDATION_PAYLOAD_LIST((listptrv)))
#define VCHECK_MASK(maskv) \
    MB_VALIDATION_LITERAL(MB_CHECK_MASK, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_VALIDATION_PAYLOAD_MASK((maskv)))
#define VCHECK_MASK_EXC(maskv, errorv) \
    MB_VALIDATION_LITERAL(MB_CHECK_MASK, (errorv), MB_VALIDATION_PAYLOAD_MASK((maskv)))
#define VCHECK_USER(validatorv) \
    MB_VALIDATION_LITERAL(MB_CHECK_USER, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_VALIDATION_PAYLOAD_USER((validatorv)))

#define MB_VALIDATION_LIST(name, arrayv) \
    static const MbValidationList name = MB_VALIDATION_LIST_INIT((arrayv), (sizeof(arrayv) / sizeof((arrayv)[0])), sizeof((arrayv)[0]))

#define VREG(first_addrv, reg_countv, validationv) \
    { (uint16_t)(first_addrv), (uint16_t)(reg_countv), (validationv) }
/* A VCHECK expression remains a value. A static C table needs a nested
 * initializer for the same metadata and payload, not a compound literal. */
#define MB_VREG_ROW(addr, count, kind, error, flags, ...) \
    { (uint16_t)(addr), (uint16_t)(count), { MB_VALIDATION_META_FLAGS(kind, error, flags), __VA_ARGS__ } }
#define VREG_RANGE_S_CC(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_CC, MB_VALIDATION_PAYLOAD_RANGE_S(minv, maxv))
#define VREG_RANGE_S_CO(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_CO, MB_VALIDATION_PAYLOAD_RANGE_S(minv, maxv))
#define VREG_RANGE_S_OC(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_OC, MB_VALIDATION_PAYLOAD_RANGE_S(minv, maxv))
#define VREG_RANGE_S_OO(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_OO, MB_VALIDATION_PAYLOAD_RANGE_S(minv, maxv))
#define VREG_RANGE_S_CC_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_CC, MB_VALIDATION_PAYLOAD_RANGE_S(minv, maxv))
#define VREG_RANGE_S_CO_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_CO, MB_VALIDATION_PAYLOAD_RANGE_S(minv, maxv))
#define VREG_RANGE_S_OC_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_OC, MB_VALIDATION_PAYLOAD_RANGE_S(minv, maxv))
#define VREG_RANGE_S_OO_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_OO, MB_VALIDATION_PAYLOAD_RANGE_S(minv, maxv))

#define VREG_RANGE_U_CC(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_CC, MB_VALIDATION_PAYLOAD_RANGE_U(minv, maxv))
#define VREG_RANGE_U_CO(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_CO, MB_VALIDATION_PAYLOAD_RANGE_U(minv, maxv))
#define VREG_RANGE_U_OC(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_OC, MB_VALIDATION_PAYLOAD_RANGE_U(minv, maxv))
#define VREG_RANGE_U_OO(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_OO, MB_VALIDATION_PAYLOAD_RANGE_U(minv, maxv))
#define VREG_RANGE_U_CC_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_CC, MB_VALIDATION_PAYLOAD_RANGE_U(minv, maxv))
#define VREG_RANGE_U_CO_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_CO, MB_VALIDATION_PAYLOAD_RANGE_U(minv, maxv))
#define VREG_RANGE_U_OC_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_OC, MB_VALIDATION_PAYLOAD_RANGE_U(minv, maxv))
#define VREG_RANGE_U_OO_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_OO, MB_VALIDATION_PAYLOAD_RANGE_U(minv, maxv))

#define VREG_RANGE_F_CC(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_CC, MB_VALIDATION_PAYLOAD_RANGE_F(minv, maxv))
#define VREG_RANGE_F_CO(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_CO, MB_VALIDATION_PAYLOAD_RANGE_F(minv, maxv))
#define VREG_RANGE_F_OC(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_OC, MB_VALIDATION_PAYLOAD_RANGE_F(minv, maxv))
#define VREG_RANGE_F_OO(first_addrv, reg_countv, minv, maxv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, MB_RANGE_OO, MB_VALIDATION_PAYLOAD_RANGE_F(minv, maxv))
#define VREG_RANGE_F_CC_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_CC, MB_VALIDATION_PAYLOAD_RANGE_F(minv, maxv))
#define VREG_RANGE_F_CO_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_CO, MB_VALIDATION_PAYLOAD_RANGE_F(minv, maxv))
#define VREG_RANGE_F_OC_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_OC, MB_VALIDATION_PAYLOAD_RANGE_F(minv, maxv))
#define VREG_RANGE_F_OO_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_RANGE, errorv, MB_RANGE_OO, MB_VALIDATION_PAYLOAD_RANGE_F(minv, maxv))

#define VREG_RANGE_S(first_addrv, reg_countv, minv, maxv) \
    VREG_RANGE_S_CC((first_addrv), (reg_countv), (minv), (maxv))
#define VREG_RANGE_S_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    VREG_RANGE_S_CC_EXC((first_addrv), (reg_countv), (minv), (maxv), (errorv))
#define VREG_RANGE_U(first_addrv, reg_countv, minv, maxv) \
    VREG_RANGE_U_CC((first_addrv), (reg_countv), (minv), (maxv))
#define VREG_RANGE_U_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    VREG_RANGE_U_CC_EXC((first_addrv), (reg_countv), (minv), (maxv), (errorv))
#define VREG_RANGE_F(first_addrv, reg_countv, minv, maxv) \
    VREG_RANGE_F_CC((first_addrv), (reg_countv), (minv), (maxv))
#define VREG_RANGE_F_EXC(first_addrv, reg_countv, minv, maxv, errorv) \
    VREG_RANGE_F_CC_EXC((first_addrv), (reg_countv), (minv), (maxv), (errorv))
#define VREG_LIST_REF(first_addrv, reg_countv, listptrv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_LIST, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, 0u, MB_VALIDATION_PAYLOAD_LIST(listptrv))
#define VREG_LIST_REF_EXC(first_addrv, reg_countv, listptrv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_LIST, errorv, 0u, MB_VALIDATION_PAYLOAD_LIST(listptrv))
#define VREG_MASK(first_addrv, reg_countv, maskv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_MASK, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, 0u, MB_VALIDATION_PAYLOAD_MASK(maskv))
#define VREG_MASK_EXC(first_addrv, reg_countv, maskv, errorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_MASK, errorv, 0u, MB_VALIDATION_PAYLOAD_MASK(maskv))
#define VREG_USER(first_addrv, reg_countv, validatorv) \
    MB_VREG_ROW(first_addrv, reg_countv, MB_CHECK_USER, MB_VALIDATION_EXC_ILLEGAL_DATA_VALUE, 0u, MB_VALIDATION_PAYLOAD_USER(validatorv))

#define MB_REG_ACCESS_READ_MASK   0x0Fu
#define MB_REG_ACCESS_WRITE_MASK  0x0Fu
#define MB_REG_ACCESS_WRITE_SHIFT 4u

#if defined(MB_USE_PACKED_TABLE)
#define MB_REG_ACCESS_PACK(readv, writev) \
    ((uint8_t)(((uint8_t)(readv) & MB_REG_ACCESS_READ_MASK) | \
               (((uint8_t)(writev) & MB_REG_ACCESS_WRITE_MASK) << MB_REG_ACCESS_WRITE_SHIFT)))

#define MB_REG_ACCESS_READ(accessv) \
    ((MbAccessLevel)((accessv) & MB_REG_ACCESS_READ_MASK))

#define MB_REG_ACCESS_WRITE(accessv) \
    ((MbAccessLevel)(((accessv) >> MB_REG_ACCESS_WRITE_SHIFT) & MB_REG_ACCESS_WRITE_MASK))
#else
#if defined(__cplusplus)
static inline MB_CPP_CONSTEXPR mb_reg_access_t mbRegAccessPack(MbAccessLevel readv, MbAccessLevel writev)
{
    return mb_reg_access_t(readv, writev);
}
#define MB_REG_ACCESS_PACK(readv, writev) \
    mbRegAccessPack((MbAccessLevel)(readv), (MbAccessLevel)(writev))
#else
#define MB_REG_ACCESS_PACK(readv, writev) \
    { (MbAccessLevel)(readv), (MbAccessLevel)(writev) }
#endif

#define MB_REG_ACCESS_READ(accessv) \
    ((MbAccessLevel)((accessv).read))

#define MB_REG_ACCESS_WRITE(accessv) \
    ((MbAccessLevel)((accessv).write))
#endif

#define AREG(first_addrv, reg_countv, readv, writev) \
    { (uint16_t)(first_addrv), (uint16_t)(reg_countv), MB_REG_ACCESS_PACK((readv), (writev)) }

/* ========================================================================
 * SECTION 2: Getter/Setter Function Pointer Types
 * ======================================================================== */

/**
 * MbGetter - callback to read a register value
 *
 * Parameters:
 *   base_addr  Register descriptor start address.
 *   offset     Register offset from base_addr, in Modbus words.
 *   out     Typed output view for the native register value
 *   word_count   Number of 16-bit Modbus words defined by the item
 *   ctx     Opaque context (typically hardware manager or user data)
 *
 * Returns:
 *   0 on success, nonzero error code on failure
 *
 * NOTE:
 *   - The core performs byteswap / pack-unpack outside the callback.
 *   - Getter must read or synthesize the native in-memory representation only.
 *   - For strings and custom byte-oriented payloads, use out->bytes or out->str.
 *   - If getter is NULL, read is done directly from descriptor value_ptr pointer.
 */
typedef int (*MbGetter)(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t word_count, void* ctx);

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
#define MB_SETTER_SHOULD_VALIDATE(is_validation_pass) ((is_validation_pass) != 0u)
#define MB_SETTER_SHOULD_APPLY(is_validation_pass)    ((is_validation_pass) == 0u)
#else
#define MB_SETTER_SHOULD_VALIDATE(is_validation_pass) ((void)(is_validation_pass), 1u)
#define MB_SETTER_SHOULD_APPLY(is_validation_pass)    ((void)(is_validation_pass), 1u)
#endif


/**
 * MbSetter - callback to write a register value
 *
 * Parameters:
 *   base_addr  Register descriptor start address.
 *   offset     Register offset from base_addr, in Modbus words.
 *   in      Typed input view containing the native register value
 *   word_count   Number of 16-bit Modbus words defined by the item
 *   is_validation_pass  (PREVALIDATE policy): 1 for pre-validation, 0 for execution
 *   ctx     Opaque context (typically hardware manager or user data)
 *
 * Returns:
 *   - MB_SETTER_OK (0) on success
 *   - MB_SETTER_ERROR or other nonzero value on failure
 *   See mb_setter_codes.h for standard return codes.
 *
 * TWO-PHASE VALIDATION (with MB_WRITE_POLICY_PREVALIDATE):
 *
 *   Phase 1 (is_validation_pass=1): Pre-validation
 *   - Check value validity WITHOUT side effects or storage writes
 *   - Return MB_SETTER_ERROR to reject invalid ranges/formats
 *   - Error is DEFERRED; all other items still checked
 *
 *   Phase 2 (is_validation_pass=0): Execution
 *   - Actually write value to storage/hardware
 *   - Value was already validated in Phase 1; do not repeat value checks here
 *   - Return MB_SETTER_ERROR if write fails (e.g., I/O error)
 *
 *   Use MB_SETTER_SHOULD_VALIDATE(is_validation_pass) for validation checks and
 *   MB_SETTER_SHOULD_APPLY(is_validation_pass) for side effects. When
 *   MB_WRITE_POLICY_DIRECT is selected, both macros are true in the single setter
 *   call, so the setter validates and then applies in one pass.
 *
 *   ERROR PRIORITY: Address > Access > Policy > ValueError
 *   - This ensures structural errors (address/access) reported before value errors
 *
 * EXAMPLE:
 *   @code
 *   int my_register_setter(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words,
 *                          uint8_t is_validation_pass, void* ctx) {
 *       if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass)) {
 *           if (in->u16 > 5000u) {
 *               return MB_SETTER_ERROR;  // Validation failed
 *           }
 *       }
 *       if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
 *           return MB_SETTER_OK;
 *       }
 *       // Execution: apply only.
 *       if (write_to_device(ctx, in->u16) < 0) {
 *           return MB_SETTER_ERROR;  // I/O failed
 *       }
 *       return MB_SETTER_OK;
 *   }
 *   @endcode
 *
 * NOTE:
 *   - The core performs byteswap / pack-unpack outside the callback.
 *   - Setter receives the native in-memory representation only.
 *   - For strings and custom byte-oriented payloads, use in->bytes or in->str.
 *   - If setter is NULL, write is done directly to MbHoldingRegItem.value_ptr pointer.
 *   - With MB_WRITE_POLICY_DIRECT, only Phase 2 (is_validation_pass=0) is called.
 */
typedef int (*MbSetter)(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t word_count, uint8_t is_validation_pass, void* ctx);
/* ========================================================================
 * SECTION 3: Descriptor Layout
 * ======================================================================== */

/**
 * MbHoldingRegItem - holding-register descriptor layout
 *
 * Access levels are defined in MbRegAccessRule[] tables.
 * Compact profile: `len` uses bits 0..6 for Modbus-register width and bit 7
 * for write-full. Extended descriptor rows use bits 0..14 plus bit 15.
 */
typedef struct {
    uint16_t       addr;           /* Register address */
    mb_reg_len_t   len;            /* length; packed builds also store write-full flag here */
    uint8_t        type;           /* MbDataType storage */
#if !defined(MB_USE_PACKED_TABLE)
    uint8_t        write_full;     /* full-write policy for partial writes */
#endif
    const void*    value_ptr;          /* -> data in RAM */
    MB_HREG_CALLBACK_FIELDS
} MbHoldingRegItem;

/**
 * MbInputRegItem - input-register descriptor layout
 *
 * Input registers are read-only in Modbus, so this descriptor intentionally
 * omits setter and write-full metadata.
 */
typedef struct {
    uint16_t       addr;           /* Register address */
    mb_reg_len_t   len;            /* length in Modbus-register words */
    uint8_t        type;           /* MbDataType storage */
    const void*    value_ptr;          /* -> data in RAM */
    MB_IREG_CALLBACK_FIELDS
} MbInputRegItem;

/* ========================================================================
 * SECTION 4: Table Initializer Macros
 * ======================================================================== */

/**
 * Holding descriptors:
 *   HREG(addr, len, type, value_ptr)
 *   HREG(addr, len, type, value_ptr, get, set)
 *   HREG_F(addr, len, type, value_ptr, write_full)
 *   HREG_F(addr, len, type, value_ptr, get, set, write_full)
 *
 * Input descriptors:
 *   IREG(addr, len, type, value_ptr)
 *   IREG(addr, len, type, value_ptr, get)
 *
 * Array descriptors are direct-storage convenience forms. They expose a
 * contiguous window of scalar array elements as if the table contained one
 * descriptor per element. 8-bit element types still consume one Modbus word
 * per element.
 *   HREG_A(addr, type, array, count)
 *   HREG_A_FROM(addr, type, array, first, count)
 *   HREG_A_F(addr, type, array, count, write_full)
 *   HREG_A_F_FROM(addr, type, array, first, count, write_full)
 *   IREG_A(addr, type, array, count)
 *   IREG_A_FROM(addr, type, array, first, count)
 *
 * Field-array forms emit count ordinary descriptors with direct pointers
 * to the same named scalar field in each structure. count must expand to
 * a decimal token 1..256; see mb_register_field.h for the full contract.
 *   HREG_FIELD_A(addr, type, array, field, count)
 *   HREG_FIELD_A_FROM(addr, type, array, field, first, count)
 *   HREG_FIELD_A_F(addr, type, array, field, count, write_full)
 *   HREG_FIELD_A_F_FROM(addr, type, array, field, first, count, write_full)
 *   IREG_FIELD_A(addr, type, array, field, count)
 *   IREG_FIELD_A_FROM(addr, type, array, field, first, count)
 *
 * Checked string-array forms require an actual one-byte-element array,
 * not a pointer. They reject a compile-time-known capacity smaller than
 * `words * 2`; extra capacity is allowed.
 *   HREG_STRING_BUFFER(addr, words, buffer)
 *   HREG_STRING_BUFFER_F(addr, words, buffer, write_full)
 *   IREG_STRING_BUFFER(addr, words, buffer)
 *
 * Safe initializer macros that work for both packed and unpacked layouts.
 * Register validation is defined in a separate MbRegValidationRule table.
 * Access levels are defined in separate MbRegAccessRule tables.
 *
 * Parameters:
 *   addr    Register address (e.g., 40001)
 *   len     Length in Modbus registers (0..127)
 *   type    Data type (MbDataType; built-in or user-defined)
 *   value_ptr   Pointer to data storage in RAM (e.g., &my_variable)
 *   get     Getter callback or NULL (callback-enabled builds only)
 *   set     Setter callback or NULL (holding callback-enabled builds only)
 *   wfull   Holding write-full policy (0 or 1)
 */

#define MB_REG_PP_CAT_(a, b) a##b
#define MB_REG_PP_CAT(a, b) MB_REG_PP_CAT_(a, b)
#define MB_REG_PP_NARG_( \
    _1, _2, _3, _4, _5, _6, _7, _8, N, ...) N
#define MB_REG_PP_NARG(...) \
    MB_REG_PP_NARG_(__VA_ARGS__, 8, 7, 6, 5, 4, 3, 2, 1, 0)

#if defined(MB_USE_PACKED_TABLE)
#define MB_HREG_INIT_FIELDS(addr, len, type, value_ptr, wfull) \
        (addr), \
        MB_REG_PACK_LEN(MB_REG_LEN_CHECKED(len), (wfull)), \
        (uint8_t)(type), \
        (value_ptr)
#else
#define MB_HREG_INIT_FIELDS(addr, len, type, value_ptr, wfull) \
        (addr), \
        MB_REG_PACK_LEN(MB_REG_LEN_CHECKED(len), (wfull)), \
        (uint8_t)(type), \
        (uint8_t)((wfull) ? 1u : 0u), \
        (value_ptr)
#endif

#define MB_HREG_INIT(addr, len, type, value_ptr, get, set, wfull) \
    { \
        MB_HREG_INIT_FIELDS((addr), (len), (type), (value_ptr), (wfull)) \
        MB_HREG_CALLBACK_INIT((get), (set)) \
    }

#define MB_HREG_4(addr, len, type, value_ptr) \
    MB_HREG_INIT((addr), (len), (type), (value_ptr), NULL, NULL, 0u)

#if defined(MB_FEATURE_REG_CALLBACKS)
  #define MB_HREG_6(addr, len, type, value_ptr, get, set) \
      MB_HREG_INIT((addr), (len), (type), (value_ptr), (get), (set), 0u)
#else
  #define MB_HREG_6(addr, len, type, value_ptr, get, set) \
      MB_ERROR_HREG_CALLBACKS_REQUIRE_MB_FEATURE_REG_CALLBACKS
#endif

#define HREG(...) \
    MB_REG_PP_CAT(MB_HREG_, MB_REG_PP_NARG(__VA_ARGS__))(__VA_ARGS__)

#define MB_HREG_F_5(addr, len, type, value_ptr, wfull) \
    MB_HREG_INIT((addr), (len), (type), (value_ptr), NULL, NULL, (wfull))

#if defined(MB_FEATURE_REG_CALLBACKS)
  #define MB_HREG_F_7(addr, len, type, value_ptr, get, set, wfull) \
      MB_HREG_INIT((addr), (len), (type), (value_ptr), (get), (set), (wfull))
#else
  #define MB_HREG_F_7(addr, len, type, value_ptr, get, set, wfull) \
      MB_ERROR_HREG_CALLBACKS_REQUIRE_MB_FEATURE_REG_CALLBACKS
#endif

#define HREG_F(...) \
    MB_REG_PP_CAT(MB_HREG_F_, MB_REG_PP_NARG(__VA_ARGS__))(__VA_ARGS__)

#define HREG_A(addr, type, array, count) \
    MB_HREG_INIT((addr), MB_REG_ARRAY_WORD_LEN_CHECKED((type), (array), 0u, (count)), (type), &((array)[0]), NULL, NULL, 0u)

#define HREG_A_FROM(addr, type, array, first, count) \
    MB_HREG_INIT((addr), MB_REG_ARRAY_WORD_LEN_CHECKED((type), (array), (first), (count)), (type), &((array)[first]), NULL, NULL, 0u)

#define HREG_A_F(addr, type, array, count, wfull) \
    MB_HREG_INIT((addr), MB_REG_ARRAY_WORD_LEN_CHECKED((type), (array), 0u, (count)), (type), &((array)[0]), NULL, NULL, (wfull))

#define HREG_A_F_FROM(addr, type, array, first, count, wfull) \
    MB_HREG_INIT((addr), MB_REG_ARRAY_WORD_LEN_CHECKED((type), (array), (first), (count)), (type), &((array)[first]), NULL, NULL, (wfull))

#define HREG_STRING_BUFFER(addr, words, buffer) \
    MB_HREG_INIT((addr), MB_REG_STRING_BUFFER_LEN_CHECKED((words), (buffer)), MB_TYPE_STRING, &((buffer)[0]), NULL, NULL, 0u)

#define HREG_STRING_BUFFER_F(addr, words, buffer, wfull) \
    MB_HREG_INIT((addr), MB_REG_STRING_BUFFER_LEN_CHECKED((words), (buffer)), MB_TYPE_STRING, &((buffer)[0]), NULL, NULL, (wfull))

#define MB_IREG_INIT(addr, len, type, value_ptr, get) \
    { \
        (addr), \
        MB_REG_PACK_LEN(MB_REG_LEN_CHECKED(len), 0u), \
        (uint8_t)(type), \
        (value_ptr) \
        MB_IREG_CALLBACK_INIT((get)) \
    }

#define MB_IREG_4(addr, len, type, value_ptr) \
    MB_IREG_INIT((addr), (len), (type), (value_ptr), NULL)

#if defined(MB_FEATURE_REG_CALLBACKS)
  #define MB_IREG_5(addr, len, type, value_ptr, get) \
      MB_IREG_INIT((addr), (len), (type), (value_ptr), (get))
#else
  #define MB_IREG_5(addr, len, type, value_ptr, get) \
      MB_ERROR_IREG_CALLBACKS_REQUIRE_MB_FEATURE_REG_CALLBACKS
#endif

#define IREG(...) \
    MB_REG_PP_CAT(MB_IREG_, MB_REG_PP_NARG(__VA_ARGS__))(__VA_ARGS__)

#define IREG_A(addr, type, array, count) \
    MB_IREG_INIT((addr), MB_REG_ARRAY_WORD_LEN_CHECKED((type), (array), 0u, (count)), (type), &((array)[0]), NULL)

#define IREG_A_FROM(addr, type, array, first, count) \
    MB_IREG_INIT((addr), MB_REG_ARRAY_WORD_LEN_CHECKED((type), (array), (first), (count)), (type), &((array)[first]), NULL)

#define IREG_STRING_BUFFER(addr, words, buffer) \
    MB_IREG_INIT((addr), MB_REG_STRING_BUFFER_LEN_CHECKED((words), (buffer)), MB_TYPE_STRING, &((buffer)[0]), NULL)

#include "mb_register_field.h"

#endif  /* MB_REGISTER_ITEM_H */
