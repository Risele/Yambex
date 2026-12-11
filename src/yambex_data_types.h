/**
 * @file mb_data_types.h
 * @brief Public data-type definitions and Modbus word packing logic.
 *
 * File responsibility:
 *   - defines built-in register data types
 *   - reserves a range for user-defined types
 *   - generates optional application data types from YAMBEX_USER_TYPES
 *
 * Integrators who need extra register formats provide one project header via
 * YAMBEX_USER_TYPES_HEADER. That header defines native types, codecs, and a
 * YAMBEX_USER_TYPES(X) manifest; this file generates the matching enum values,
 * MbValue members, size helpers, activation, and codec dispatch.
 */

#ifndef MB_DATA_TYPES_H
#define MB_DATA_TYPES_H

#include <stdint.h>
#include <string.h>

/* Direct users of this header also load the project manifest before defaults.
 * Normal public include paths load the same guarded header from mb_config.h.
 * Every translation unit in one binary must use the same project header.
 */
#if defined(YAMBEX_USER_TYPES_HEADER) && !defined(YAMBEX_USER_TYPES)
#define MB_USER_TYPES_HEADER_STRINGIFY_(value) #value
#define MB_USER_TYPES_HEADER_STRINGIFY(value) MB_USER_TYPES_HEADER_STRINGIFY_(value)
#include MB_USER_TYPES_HEADER_STRINGIFY(YAMBEX_USER_TYPES_HEADER)
#undef MB_USER_TYPES_HEADER_STRINGIFY
#undef MB_USER_TYPES_HEADER_STRINGIFY_
#endif

#include "yambex/mb_config_common_validate.h"

#if !defined(YAMBEX_USER_TYPES)
#define YAMBEX_USER_TYPES(X)
#endif

#ifndef MB_STRING_PAD_CHAR
#error "MB_STRING_PAD_CHAR must be defined in mb_config.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MB_TYPE_UINT8 = 0,
    MB_TYPE_UINT16,
    MB_TYPE_UINT32_ABCD,
    MB_TYPE_UINT64_ABCDEFGH,
    MB_TYPE_INT8,
    MB_TYPE_INT16,
    MB_TYPE_INT32_ABCD,
    MB_TYPE_INT64_ABCDEFGH,
    MB_TYPE_FLOAT_ABCD,
    MB_TYPE_STRING,

    /* Alternate built-in wire layouts.  The canonical values above keep
     * their pre-1.0 numeric IDs; new layouts are appended so existing
     * generated/configured tables do not silently change meaning. */
    MB_TYPE_UINT32_BADC = 10,
    MB_TYPE_UINT32_CDAB,
    MB_TYPE_UINT32_DCBA,
    MB_TYPE_INT32_BADC,
    MB_TYPE_INT32_CDAB,
    MB_TYPE_INT32_DCBA,
    MB_TYPE_FLOAT_BADC,
    MB_TYPE_FLOAT_CDAB,
    MB_TYPE_FLOAT_DCBA,
    MB_TYPE_UINT64_BADCFEHG,
    MB_TYPE_UINT64_GHEFCDAB,
    MB_TYPE_UINT64_HGFEDCBA,
    MB_TYPE_INT64_BADCFEHG,
    MB_TYPE_INT64_GHEFCDAB,
    MB_TYPE_INT64_HGFEDCBA,
#define MB_DECLARE_USER_DATA_TYPE(symbol, id, native_type, member, words, to_wire, from_wire) \
    MB_TYPE_##symbol = (id),
    YAMBEX_USER_TYPES(MB_DECLARE_USER_DATA_TYPE)
#undef MB_DECLARE_USER_DATA_TYPE
    MB_TYPE_USER_BASE = 0x80
} MbDataType;

/* Short built-in names are project-configurable aliases.  A project may
 * define, for example, MB_TYPE_FLOAT as MB_TYPE_FLOAT_CDAB before including
 * Yambex headers.  Explicit layout names always retain the meaning stated in
 * their suffix, which permits mixed-layout descriptors in the same map. */
#ifndef MB_TYPE_UINT32
#define MB_TYPE_UINT32 MB_TYPE_UINT32_ABCD
#endif
#ifndef MB_TYPE_INT32
#define MB_TYPE_INT32 MB_TYPE_INT32_ABCD
#endif
#ifndef MB_TYPE_FLOAT
#define MB_TYPE_FLOAT MB_TYPE_FLOAT_ABCD
#endif
#ifndef MB_TYPE_UINT64
#define MB_TYPE_UINT64 MB_TYPE_UINT64_ABCDEFGH
#endif
#ifndef MB_TYPE_INT64
#define MB_TYPE_INT64 MB_TYPE_INT64_ABCDEFGH
#endif

#if defined(__cplusplus)
#define MB_TYPE_ALIAS_STATIC_ASSERT(condition, message) static_assert((condition), message)
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#define MB_TYPE_ALIAS_STATIC_ASSERT(condition, message) _Static_assert((condition), message)
#else
#define MB_TYPE_ALIAS_STATIC_ASSERT_JOIN_(a, b) a##b
#define MB_TYPE_ALIAS_STATIC_ASSERT_JOIN(a, b) MB_TYPE_ALIAS_STATIC_ASSERT_JOIN_(a, b)
#define MB_TYPE_ALIAS_STATIC_ASSERT(condition, message) \
    typedef char MB_TYPE_ALIAS_STATIC_ASSERT_JOIN(mb_type_alias_assert_, __LINE__)[(condition) ? 1 : -1]
#endif

#define MB_TYPE_IS_UINT32_VALUE(typev) \
    ((typev) == MB_TYPE_UINT32_ABCD || (typev) == MB_TYPE_UINT32_BADC || \
     (typev) == MB_TYPE_UINT32_CDAB || (typev) == MB_TYPE_UINT32_DCBA)
#define MB_TYPE_IS_INT32_VALUE(typev) \
    ((typev) == MB_TYPE_INT32_ABCD || (typev) == MB_TYPE_INT32_BADC || \
     (typev) == MB_TYPE_INT32_CDAB || (typev) == MB_TYPE_INT32_DCBA)
#define MB_TYPE_IS_FLOAT_VALUE(typev) \
    ((typev) == MB_TYPE_FLOAT_ABCD || (typev) == MB_TYPE_FLOAT_BADC || \
     (typev) == MB_TYPE_FLOAT_CDAB || (typev) == MB_TYPE_FLOAT_DCBA)
#define MB_TYPE_IS_UINT64_VALUE(typev) \
    ((typev) == MB_TYPE_UINT64_ABCDEFGH || (typev) == MB_TYPE_UINT64_BADCFEHG || \
     (typev) == MB_TYPE_UINT64_GHEFCDAB || (typev) == MB_TYPE_UINT64_HGFEDCBA)
#define MB_TYPE_IS_INT64_VALUE(typev) \
    ((typev) == MB_TYPE_INT64_ABCDEFGH || (typev) == MB_TYPE_INT64_BADCFEHG || \
     (typev) == MB_TYPE_INT64_GHEFCDAB || (typev) == MB_TYPE_INT64_HGFEDCBA)

MB_TYPE_ALIAS_STATIC_ASSERT(MB_TYPE_IS_UINT32_VALUE(MB_TYPE_UINT32),
                            "MB_TYPE_UINT32 must name a uint32 wire layout");
MB_TYPE_ALIAS_STATIC_ASSERT(MB_TYPE_IS_INT32_VALUE(MB_TYPE_INT32),
                            "MB_TYPE_INT32 must name an int32 wire layout");
MB_TYPE_ALIAS_STATIC_ASSERT(MB_TYPE_IS_FLOAT_VALUE(MB_TYPE_FLOAT),
                            "MB_TYPE_FLOAT must name a float wire layout");
MB_TYPE_ALIAS_STATIC_ASSERT(MB_TYPE_IS_UINT64_VALUE(MB_TYPE_UINT64),
                            "MB_TYPE_UINT64 must name a uint64 wire layout");
MB_TYPE_ALIAS_STATIC_ASSERT(MB_TYPE_IS_INT64_VALUE(MB_TYPE_INT64),
                            "MB_TYPE_INT64 must name an int64 wire layout");

#undef MB_TYPE_ALIAS_STATIC_ASSERT
#if !defined(__cplusplus) && (!defined(__STDC_VERSION__) || (__STDC_VERSION__ < 201112L))
#undef MB_TYPE_ALIAS_STATIC_ASSERT_JOIN
#undef MB_TYPE_ALIAS_STATIC_ASSERT_JOIN_
#endif

static inline uint8_t mbDataTypeIsUInt32(MbDataType type)
{
    return (uint8_t)(MB_TYPE_IS_UINT32_VALUE(type) ? 1u : 0u);
}

static inline uint8_t mbDataTypeIsInt32(MbDataType type)
{
    return (uint8_t)(MB_TYPE_IS_INT32_VALUE(type) ? 1u : 0u);
}

static inline uint8_t mbDataTypeIsFloat(MbDataType type)
{
    return (uint8_t)(MB_TYPE_IS_FLOAT_VALUE(type) ? 1u : 0u);
}

static inline uint8_t mbDataTypeIsUInt64(MbDataType type)
{
    return (uint8_t)(MB_TYPE_IS_UINT64_VALUE(type) ? 1u : 0u);
}

static inline uint8_t mbDataTypeIsInt64(MbDataType type)
{
    return (uint8_t)(MB_TYPE_IS_INT64_VALUE(type) ? 1u : 0u);
}

/**
 * @brief Typed register-value view used by public register callback APIs.
 *
 * The union exposes one raw byte buffer plus scalar built-in payload views.
 * Helper array views like regs[] are intentionally excluded from this first
 * typed-callback wave. Multi-register assembly remains explicit user logic.
 *
 * Capacity contract:
 * - bytes[] provides exactly MB_LONGEST_TYPE_BYTES of staging capacity
 * - sizeof(MbValue) may be larger because union alignment rounds its size up
 * - MB_LONGEST_TYPE_BYTES must cover the largest native register datatype in use
 */
typedef union {
    uint8_t  bytes[MB_LONGEST_TYPE_BYTES];
    uint8_t  u8;
#if (MB_LONGEST_TYPE_BYTES >= 2u)
    uint16_t u16;
#endif
#if (MB_LONGEST_TYPE_BYTES >= 4u)
    uint32_t u32;
#endif
#if (MB_LONGEST_TYPE_BYTES >= 8u)
    uint64_t u64;
#endif
    int8_t   i8;
#if (MB_LONGEST_TYPE_BYTES >= 2u)
    int16_t  i16;
#endif
#if (MB_LONGEST_TYPE_BYTES >= 4u)
    int32_t  i32;
    float    f32;
#endif
#if (MB_LONGEST_TYPE_BYTES >= 8u)
    int64_t  i64;
#endif
    char     str[MB_LONGEST_TYPE_BYTES];
#define MB_DECLARE_USER_VALUE_MEMBER(symbol, id, native_type, member, words, to_wire, from_wire) \
    native_type member;
    YAMBEX_USER_TYPES(MB_DECLARE_USER_VALUE_MEMBER)
#undef MB_DECLARE_USER_VALUE_MEMBER
} MbValue;

#if defined(__cplusplus)
static_assert(sizeof(MbValue) >= MB_LONGEST_TYPE_BYTES,
              "MbValue must provide MB_LONGEST_TYPE_BYTES of staging capacity");
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
_Static_assert(sizeof(MbValue) >= MB_LONGEST_TYPE_BYTES,
               "MbValue must provide MB_LONGEST_TYPE_BYTES of staging capacity");
#else
typedef char mb_value_must_cover_longest_type_bytes[
    (sizeof(MbValue) >= MB_LONGEST_TYPE_BYTES) ? 1 : -1
];
#endif

/* Manifest checks are emitted in every translation unit so a bad project
 * declaration fails at compile time, before any table can be built.
 */
#if defined(__cplusplus)
#define MB_USER_TYPE_STATIC_ASSERT(name, condition, message) static_assert((condition), message)
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#define MB_USER_TYPE_STATIC_ASSERT(name, condition, message) _Static_assert((condition), message)
#else
#define MB_USER_TYPE_STATIC_ASSERT(name, condition, message) \
    typedef char mb_user_type_assert_##name[(condition) ? 1 : -1]
#endif

/* A reduced slave request limit must not reject types used by master profiles.
 * Keep the historical slave-only check; each role validates actual requests. */
#if defined(MB_FEATURE_MASTER)
#define MB_USER_TYPE_WORD_LIMIT 125u
#else
#define MB_USER_TYPE_WORD_LIMIT MB_MAX_REGS_PER_REQ
#endif
#define MB_VALIDATE_USER_DATA_TYPE(symbol, id, native_type, member, words, to_wire, from_wire) \
    MB_USER_TYPE_STATIC_ASSERT(symbol##_id, (id) >= 0x80u && (id) <= 0xFFu, \
                               "Yambex user type ID must be in 0x80..0xFF"); \
    MB_USER_TYPE_STATIC_ASSERT(symbol##_words, (words) > 0u && (words) <= MB_USER_TYPE_WORD_LIMIT, \
                               "Yambex user type word count is invalid"); \
    MB_USER_TYPE_STATIC_ASSERT(symbol##_native_size, sizeof(native_type) <= MB_LONGEST_TYPE_BYTES, \
                               "MB_LONGEST_TYPE_BYTES is too small for a Yambex user type"); \
    MB_USER_TYPE_STATIC_ASSERT(symbol##_wire_size, sizeof(native_type) <= ((size_t)(words) * 2u), \
                               "Yambex user type does not fit its Modbus word count");
YAMBEX_USER_TYPES(MB_VALIDATE_USER_DATA_TYPE)
#undef MB_VALIDATE_USER_DATA_TYPE
#undef MB_USER_TYPE_WORD_LIMIT

/* Duplicate numeric IDs produce duplicate case labels. */
static inline void mbDataTypeValidateUserIds(void)
{
    switch (0u) {
#define MB_VALIDATE_USER_DATA_TYPE_ID(symbol, id, native_type, member, words, to_wire, from_wire) \
        case (id): break;
        YAMBEX_USER_TYPES(MB_VALIDATE_USER_DATA_TYPE_ID)
#undef MB_VALIDATE_USER_DATA_TYPE_ID
        default: break;
    }
}

/* Function arguments provide a portable C/C++ signature check. Builds are expected
 * to treat incompatible-function-pointer diagnostics as errors.
 */
typedef int8_t (*MbUserDataTypeCodec)(void* storage, uint16_t word_count);
static inline void mbDataTypeCheckCodecSignature(MbUserDataTypeCodec codec)
{
    (void)codec;
}
static inline void mbDataTypeValidateUserCodecSignatures(void)
{
#define MB_VALIDATE_USER_DATA_TYPE_CODECS(symbol, id, native_type, member, words, to_wire, from_wire) \
    mbDataTypeCheckCodecSignature(to_wire); \
    mbDataTypeCheckCodecSignature(from_wire);
    YAMBEX_USER_TYPES(MB_VALIDATE_USER_DATA_TYPE_CODECS)
#undef MB_VALIDATE_USER_DATA_TYPE_CODECS
}

#undef MB_USER_TYPE_STATIC_ASSERT

/**
 * @brief Returns the default Modbus register width for a built-in data type.
 *
 * User-type cases are generated from YAMBEX_USER_TYPES so applications do not
 * edit this helper.
 *
 * @param type Data type selector.
 * @return Default width in 16-bit Modbus registers.
 *         Returns `0u` for variable-width types such as `MB_TYPE_STRING`
 *         and for unsupported/user-defined types that require explicit length.
 */
static inline uint16_t mbDataTypeDefaultWordCount(MbDataType type)
{
    switch (type) {
        case MB_TYPE_UINT8:
        case MB_TYPE_UINT16:
        case MB_TYPE_INT8:
        case MB_TYPE_INT16:
#if (MB_LONGEST_TYPE_BYTES >= 2u)
            return 1u;
#else
            return (type == MB_TYPE_UINT8 || type == MB_TYPE_INT8) ? 1u : 0u;
#endif
        case MB_TYPE_UINT32_ABCD:
        case MB_TYPE_UINT32_BADC:
        case MB_TYPE_UINT32_CDAB:
        case MB_TYPE_UINT32_DCBA:
        case MB_TYPE_INT32_ABCD:
        case MB_TYPE_INT32_BADC:
        case MB_TYPE_INT32_CDAB:
        case MB_TYPE_INT32_DCBA:
        case MB_TYPE_FLOAT_ABCD:
        case MB_TYPE_FLOAT_BADC:
        case MB_TYPE_FLOAT_CDAB:
        case MB_TYPE_FLOAT_DCBA:
#if (MB_LONGEST_TYPE_BYTES >= 4u)
            return 2u;
#else
            return 0u;
#endif
        case MB_TYPE_UINT64_ABCDEFGH:
        case MB_TYPE_UINT64_BADCFEHG:
        case MB_TYPE_UINT64_GHEFCDAB:
        case MB_TYPE_UINT64_HGFEDCBA:
        case MB_TYPE_INT64_ABCDEFGH:
        case MB_TYPE_INT64_BADCFEHG:
        case MB_TYPE_INT64_GHEFCDAB:
        case MB_TYPE_INT64_HGFEDCBA:
#if (MB_LONGEST_TYPE_BYTES >= 8u)
            return 4u;
#else
            return 0u;
#endif
#define MB_USER_DATA_TYPE_WORD_COUNT_CASE(symbol, id, native_type, member, words, to_wire, from_wire) \
        case MB_TYPE_##symbol: return (uint16_t)(words);
        YAMBEX_USER_TYPES(MB_USER_DATA_TYPE_WORD_COUNT_CASE)
#undef MB_USER_DATA_TYPE_WORD_COUNT_CASE
        case MB_TYPE_STRING:
        default:
            return 0u;
    }
}

/**
 * @brief Returns the native payload size in bytes for a register value.
 *
 * For fixed-size built-in and declared user types the result is the native
 * payload width. `MB_TYPE_STRING` and unknown values fall back to wire width.
 *
 * @param type Data type selector.
 * @param word_count Number of 16-bit Modbus registers assigned to the value.
 * @return Native payload size in bytes expected for the value.
 */
static inline uint16_t mbDataTypeValueByteCount(MbDataType type, uint16_t word_count)
{
    switch (type) {
        case MB_TYPE_UINT8:
        case MB_TYPE_INT8:
            return 1u;
        case MB_TYPE_UINT16:
        case MB_TYPE_INT16:
#if (MB_LONGEST_TYPE_BYTES >= 2u)
            return 2u;
#else
            return 0u;
#endif
        case MB_TYPE_UINT32_ABCD:
        case MB_TYPE_UINT32_BADC:
        case MB_TYPE_UINT32_CDAB:
        case MB_TYPE_UINT32_DCBA:
        case MB_TYPE_INT32_ABCD:
        case MB_TYPE_INT32_BADC:
        case MB_TYPE_INT32_CDAB:
        case MB_TYPE_INT32_DCBA:
        case MB_TYPE_FLOAT_ABCD:
        case MB_TYPE_FLOAT_BADC:
        case MB_TYPE_FLOAT_CDAB:
        case MB_TYPE_FLOAT_DCBA:
#if (MB_LONGEST_TYPE_BYTES >= 4u)
            return 4u;
#else
            return 0u;
#endif
        case MB_TYPE_UINT64_ABCDEFGH:
        case MB_TYPE_UINT64_BADCFEHG:
        case MB_TYPE_UINT64_GHEFCDAB:
        case MB_TYPE_UINT64_HGFEDCBA:
        case MB_TYPE_INT64_ABCDEFGH:
        case MB_TYPE_INT64_BADCFEHG:
        case MB_TYPE_INT64_GHEFCDAB:
        case MB_TYPE_INT64_HGFEDCBA:
#if (MB_LONGEST_TYPE_BYTES >= 8u)
            return 8u;
#else
            return 0u;
#endif
#define MB_USER_DATA_TYPE_BYTE_COUNT_CASE(symbol, id, native_type, member, words, to_wire, from_wire) \
        case MB_TYPE_##symbol: return (uint16_t)sizeof(native_type);
        YAMBEX_USER_TYPES(MB_USER_DATA_TYPE_BYTE_COUNT_CASE)
#undef MB_USER_DATA_TYPE_BYTE_COUNT_CASE
        case MB_TYPE_STRING:
            return (uint16_t)(word_count * 2u);
        default:
            return (uint16_t)(word_count * 2u);
    }
}

/**
 * @brief Selects the native union member before a typed setter/validator call.
 *
 * The core first assembles the native representation through character bytes.
 * Assigning the matching member here makes the callback's typed union access
 * valid for C++ consumers instead of relying on inactive-member type punning.
 * User-type cases are generated from the selected manifest.
 */
static inline int mbDataTypeActivateValue(MbDataType type, MbValue* value, uint16_t word_count)
{
    if (!value) {
        return -1;
    }

    switch (type) {
        case MB_TYPE_UINT8: {
            uint8_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->u8 = native;
            return 0;
        }
        case MB_TYPE_INT8: {
            int8_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->i8 = native;
            return 0;
        }
#if (MB_LONGEST_TYPE_BYTES >= 2u)
        case MB_TYPE_UINT16: {
            uint16_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->u16 = native;
            return 0;
        }
        case MB_TYPE_INT16: {
            int16_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->i16 = native;
            return 0;
        }
#endif
#if (MB_LONGEST_TYPE_BYTES >= 4u)
        case MB_TYPE_UINT32_ABCD:
        case MB_TYPE_UINT32_BADC:
        case MB_TYPE_UINT32_CDAB:
        case MB_TYPE_UINT32_DCBA: {
            uint32_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->u32 = native;
            return 0;
        }
        case MB_TYPE_INT32_ABCD:
        case MB_TYPE_INT32_BADC:
        case MB_TYPE_INT32_CDAB:
        case MB_TYPE_INT32_DCBA: {
            int32_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->i32 = native;
            return 0;
        }
        case MB_TYPE_FLOAT_ABCD:
        case MB_TYPE_FLOAT_BADC:
        case MB_TYPE_FLOAT_CDAB:
        case MB_TYPE_FLOAT_DCBA: {
            float native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->f32 = native;
            return 0;
        }
#endif
#if (MB_LONGEST_TYPE_BYTES >= 8u)
        case MB_TYPE_UINT64_ABCDEFGH:
        case MB_TYPE_UINT64_BADCFEHG:
        case MB_TYPE_UINT64_GHEFCDAB:
        case MB_TYPE_UINT64_HGFEDCBA: {
            uint64_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->u64 = native;
            return 0;
        }
        case MB_TYPE_INT64_ABCDEFGH:
        case MB_TYPE_INT64_BADCFEHG:
        case MB_TYPE_INT64_GHEFCDAB:
        case MB_TYPE_INT64_HGFEDCBA: {
            int64_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->i64 = native;
            return 0;
        }
#endif
        case MB_TYPE_STRING: {
            uint16_t byte_count = (uint16_t)(word_count * 2u);
            uint16_t i;
            if (word_count == 0u || byte_count > MB_LONGEST_TYPE_BYTES) {
                return -1;
            }
            for (i = 0u; i < byte_count; i++) {
                char native = ((const char*)(const void*)value)[i];
                value->str[i] = native;
            }
            return 0;
        }
#define MB_USER_DATA_TYPE_ACTIVATE_CASE(symbol, id, native_type, member, words, to_wire, from_wire) \
        case MB_TYPE_##symbol: { \
            native_type native; \
            if (word_count != (uint16_t)(words)) { \
                return -1; \
            } \
            memcpy(&native, (const uint8_t*)(const void*)value, sizeof(native)); \
            value->member = native; \
            return 0; \
        }
        YAMBEX_USER_TYPES(MB_USER_DATA_TYPE_ACTIVATE_CASE)
#undef MB_USER_DATA_TYPE_ACTIVATE_CASE
        default:
            return -1;
    }
}

/**
 * @brief Internal byte-reversal helper used by @ref mbDataTypeByteswap.
 *
 * This helper is not part of the public extension contract; projects should
 * customize `mbDataTypeByteswap(...)` instead of calling or overriding this
 * routine directly.
 *
 * @param data Mutable byte buffer.
 * @param len Number of bytes in the buffer.
 */
static inline void mb_reverse_bytes(uint8_t* data, uint16_t len)
{
    uint16_t i = 0u;
    uint16_t j;

    if (len < 2u) {
        return;
    }

    j = (uint16_t)(len - 1u);

    while (i < j) {
        uint8_t tmp = data[i];
        data[i] = data[j];
        data[j] = tmp;
        i++;
        j--;
    }
}
static inline void mb_swap_word_bytes(uint8_t* data, uint16_t word_count)
{
    while (word_count > 0u) {
        uint8_t tmp = data[0];
        data[0] = data[1];
        data[1] = tmp;
        data += 2;
        word_count--;
    }
}

static inline void mb_reverse_word_order(uint8_t* data, uint16_t word_count)
{
    uint16_t first = 0u;
    uint16_t last;

    if (word_count < 2u) {
        return;
    }

    last = (uint16_t)(word_count - 1u);
    while (first < last) {
        uint8_t hi = data[(uint16_t)(first * 2u)];
        uint8_t lo = data[(uint16_t)(first * 2u + 1u)];
        data[(uint16_t)(first * 2u)] = data[(uint16_t)(last * 2u)];
        data[(uint16_t)(first * 2u + 1u)] = data[(uint16_t)(last * 2u + 1u)];
        data[(uint16_t)(last * 2u)] = hi;
        data[(uint16_t)(last * 2u + 1u)] = lo;
        first++;
        last--;
    }
}

/* Applies the suffix permutation to bytes already expressed in canonical
 * ABCD/ABCDEFGH order.  Every supported permutation is its own inverse and
 * commutes with the native-endian reversal, so the same operation is valid
 * in both conversion directions. */
static inline void mb_apply_builtin_wire_layout(MbDataType type, uint8_t* bytes)
{
    switch (type) {
        case MB_TYPE_UINT32_BADC:
        case MB_TYPE_INT32_BADC:
        case MB_TYPE_FLOAT_BADC:
            mb_swap_word_bytes(bytes, 2u);
            break;
        case MB_TYPE_UINT32_CDAB:
        case MB_TYPE_INT32_CDAB:
        case MB_TYPE_FLOAT_CDAB:
            mb_reverse_word_order(bytes, 2u);
            break;
        case MB_TYPE_UINT32_DCBA:
        case MB_TYPE_INT32_DCBA:
        case MB_TYPE_FLOAT_DCBA:
            mb_reverse_bytes(bytes, 4u);
            break;
        case MB_TYPE_UINT64_BADCFEHG:
        case MB_TYPE_INT64_BADCFEHG:
            mb_swap_word_bytes(bytes, 4u);
            break;
        case MB_TYPE_UINT64_GHEFCDAB:
        case MB_TYPE_INT64_GHEFCDAB:
            mb_reverse_word_order(bytes, 4u);
            break;
        case MB_TYPE_UINT64_HGFEDCBA:
        case MB_TYPE_INT64_HGFEDCBA:
            mb_reverse_bytes(bytes, 8u);
            break;
        default:
            break;
    }
}


/**
 * @brief Converts a native register value to Modbus wire order.
 *
 * This legacy name remains public for source compatibility. New code should
 * use mbDataTypeToWire(); the core uses mbDataTypeFromWire() for writes so
 * application codecs do not have to be symmetric.
 *
 * Built-in behavior:
 * - `MB_TYPE_UINT8` / `MB_TYPE_INT8`: accepts exactly 1 register and places
 *   the 8-bit value in the configured high or low byte.
 * - `MB_TYPE_UINT16` / `MB_TYPE_INT16`: accepts exactly 1 register.
 * - `MB_TYPE_UINT32` / `MB_TYPE_INT32` / `MB_TYPE_FLOAT`: accepts exactly 2 registers.
 * - `MB_TYPE_UINT64` / `MB_TYPE_INT64`: accepts exactly 4 registers.
 * - `MB_TYPE_STRING`: accepts any non-zero register count and either keeps
 *   bytes unchanged or swaps bytes inside each 16-bit register depending on
 *   `MB_STRING_SWAP_BYTES_IN_WORDS`.
 * - Manifest user types: dispatch to their native-to-wire codec.
 * - Unsupported types: return an error.
 *
 * @param type Data type selector.
 * @param storage Mutable buffer holding the native value bytes.
 * @param word_count Number of 16-bit Modbus registers represented by @p storage.
 * @return `0` on success, `-1` on invalid arguments, unsupported type, or
 *         a word count that does not match the selected built-in type.
 */
static inline int8_t mbDataTypeByteswap(MbDataType type,
                                        void* storage,
                                        uint16_t word_count)
{
    uint8_t* bytes = (uint8_t*)storage;

    if (!storage) {
        return -1;
    }

#if !defined(MB_EXPECT_BIG_ENDIAN)
    /* Little-endian system: swap bytes for multi-byte types, 8-bit types conditional */
    switch (type) {
        case MB_TYPE_UINT8:
        case MB_TYPE_INT8: {
            if (word_count != 1u) {
                return -1;
            }
            #if !defined(MB_8BIT_IN_HIGH_BYTE)
            /* MB_8BIT_IN_HIGH_BYTE undefined: 8-bit value in low byte (0x00AB) */
            /* Swap to move value to low byte */
            {
                uint8_t tmp = bytes[0];
                bytes[0] = bytes[1];
                bytes[1] = tmp;
            }
            #else
            /* MB_8BIT_IN_HIGH_BYTE defined: 8-bit value in high byte (0xAB00) */
            /* No swap - value stays in high byte */
            #endif
            return 0;
        }
        case MB_TYPE_UINT16:
        case MB_TYPE_INT16: {
#if (MB_LONGEST_TYPE_BYTES >= 2u)
            if (word_count != 1u) {
                return -1;
            }
            /* Swap bytes for 16-bit types on little-endian */
            {
                uint8_t tmp = bytes[0];
                bytes[0] = bytes[1];
                bytes[1] = tmp;
            }
            return 0;
#else
            return -1;
#endif
        }
        case MB_TYPE_UINT32_ABCD:
        case MB_TYPE_UINT32_BADC:
        case MB_TYPE_UINT32_CDAB:
        case MB_TYPE_UINT32_DCBA:
        case MB_TYPE_INT32_ABCD:
        case MB_TYPE_INT32_BADC:
        case MB_TYPE_INT32_CDAB:
        case MB_TYPE_INT32_DCBA:
        case MB_TYPE_FLOAT_ABCD:
        case MB_TYPE_FLOAT_BADC:
        case MB_TYPE_FLOAT_CDAB:
        case MB_TYPE_FLOAT_DCBA: {
#if (MB_LONGEST_TYPE_BYTES >= 4u)
            if (word_count != 2u) {
                return -1;
            }
            /* Swap bytes for 32-bit types on little-endian */
            mb_reverse_bytes(bytes, 4u);
            mb_apply_builtin_wire_layout(type, bytes);
            return 0;
#else
            return -1;
#endif
        }
        case MB_TYPE_UINT64_ABCDEFGH:
        case MB_TYPE_UINT64_BADCFEHG:
        case MB_TYPE_UINT64_GHEFCDAB:
        case MB_TYPE_UINT64_HGFEDCBA:
        case MB_TYPE_INT64_ABCDEFGH:
        case MB_TYPE_INT64_BADCFEHG:
        case MB_TYPE_INT64_GHEFCDAB:
        case MB_TYPE_INT64_HGFEDCBA: {
#if (MB_LONGEST_TYPE_BYTES >= 8u)
            if (word_count != 4u) {
                return -1;
            }
            /* Swap bytes for 64-bit types on little-endian */
            mb_reverse_bytes(bytes, 8u);
            mb_apply_builtin_wire_layout(type, bytes);
            return 0;
#else
            return -1;
#endif
        }
        case MB_TYPE_STRING: {
            if (word_count == 0u) {
                return -1;
            }
#if defined(MB_STRING_SWAP_BYTES_IN_WORDS)
            /* Swap bytes inside each 16-bit string word on little-endian. */
            mb_swap_word_bytes(bytes, word_count);
#endif
            return 0;
        }
#define MB_USER_DATA_TYPE_TO_WIRE_CASE(symbol, id, native_type, member, words, to_wire, from_wire) \
        case MB_TYPE_##symbol: \
            return (word_count == (uint16_t)(words)) ? (to_wire)(storage, word_count) : -1;
        YAMBEX_USER_TYPES(MB_USER_DATA_TYPE_TO_WIRE_CASE)
#undef MB_USER_DATA_TYPE_TO_WIRE_CASE
        default:
            return -1;
    }
#else
    /* Big-endian system: no swap for multi-byte types, 8-bit types conditional */
    switch (type) {
        case MB_TYPE_UINT8:
        case MB_TYPE_INT8: {
            if (word_count != 1u) {
                return -1;
            }
            #if !defined(MB_8BIT_IN_HIGH_BYTE)
            /* MB_8BIT_IN_HIGH_BYTE undefined: 8-bit value in low byte (0x00AB) */
            /* Swap to move value from high byte to low byte */
            {
                uint8_t tmp = bytes[0];
                bytes[0] = bytes[1];
                bytes[1] = tmp;
            }
            #else
            /* MB_8BIT_IN_HIGH_BYTE defined: 8-bit value in high byte (0xAB00) */
            /* No swap - value already in high byte */
            #endif
            return 0;
        }
        case MB_TYPE_UINT16:
        case MB_TYPE_INT16: {
#if (MB_LONGEST_TYPE_BYTES >= 2u)
            if (word_count != 1u) {
                return -1;
            }
            /* No swap needed for 16-bit types on big-endian */
            return 0;
#else
            return -1;
#endif
        }
        case MB_TYPE_UINT32_ABCD:
        case MB_TYPE_UINT32_BADC:
        case MB_TYPE_UINT32_CDAB:
        case MB_TYPE_UINT32_DCBA:
        case MB_TYPE_INT32_ABCD:
        case MB_TYPE_INT32_BADC:
        case MB_TYPE_INT32_CDAB:
        case MB_TYPE_INT32_DCBA:
        case MB_TYPE_FLOAT_ABCD:
        case MB_TYPE_FLOAT_BADC:
        case MB_TYPE_FLOAT_CDAB:
        case MB_TYPE_FLOAT_DCBA: {
#if (MB_LONGEST_TYPE_BYTES >= 4u)
            if (word_count != 2u) {
                return -1;
            }
            mb_apply_builtin_wire_layout(type, bytes);
            return 0;
#else
            return -1;
#endif
        }
        case MB_TYPE_UINT64_ABCDEFGH:
        case MB_TYPE_UINT64_BADCFEHG:
        case MB_TYPE_UINT64_GHEFCDAB:
        case MB_TYPE_UINT64_HGFEDCBA:
        case MB_TYPE_INT64_ABCDEFGH:
        case MB_TYPE_INT64_BADCFEHG:
        case MB_TYPE_INT64_GHEFCDAB:
        case MB_TYPE_INT64_HGFEDCBA: {
#if (MB_LONGEST_TYPE_BYTES >= 8u)
            if (word_count != 4u) {
                return -1;
            }
            mb_apply_builtin_wire_layout(type, bytes);
            return 0;
#else
            return -1;
#endif
        }
        case MB_TYPE_STRING: {
            if (word_count == 0u) {
                return -1;
            }
#if defined(MB_STRING_SWAP_BYTES_IN_WORDS)
            /* Swap bytes inside each 16-bit string word on big-endian. */
            mb_swap_word_bytes(bytes, word_count);
#endif
            return 0;
        }
#define MB_USER_DATA_TYPE_TO_WIRE_CASE(symbol, id, native_type, member, words, to_wire, from_wire) \
        case MB_TYPE_##symbol: \
            return (word_count == (uint16_t)(words)) ? (to_wire)(storage, word_count) : -1;
        YAMBEX_USER_TYPES(MB_USER_DATA_TYPE_TO_WIRE_CASE)
#undef MB_USER_DATA_TYPE_TO_WIRE_CASE
        default:
            return -1;
    }
#endif
}

/** Converts native bytes to Modbus wire order. */
static inline int8_t mbDataTypeToWire(MbDataType type,
                                      void* storage,
                                      uint16_t word_count)
{
    return mbDataTypeByteswap(type, storage, word_count);
}

/** Converts Modbus wire bytes to the native representation. */
static inline int8_t mbDataTypeFromWire(MbDataType type,
                                        void* storage,
                                        uint16_t word_count)
{
    if (!storage) {
        return -1;
    }

    switch (type) {
#define MB_USER_DATA_TYPE_FROM_WIRE_CASE(symbol, id, native_type, member, words, to_wire, from_wire) \
        case MB_TYPE_##symbol: \
            return (word_count == (uint16_t)(words)) ? (from_wire)(storage, word_count) : -1;
        YAMBEX_USER_TYPES(MB_USER_DATA_TYPE_FROM_WIRE_CASE)
#undef MB_USER_DATA_TYPE_FROM_WIRE_CASE
        default:
            /* Built-in transformations are reversible. */
            return mbDataTypeByteswap(type, storage, word_count);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* MB_DATA_TYPES_H */
