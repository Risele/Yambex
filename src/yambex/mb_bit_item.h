#ifndef MB_BIT_ITEM_H
#define MB_BIT_ITEM_H

#include <stdint.h>
#include "mb_register_item.h"

#if defined(MB_EXTENDED_DESCRIPTOR_ROWS)
typedef uint16_t mb_bit_len_t;
#if defined(MB_USE_PACKED_TABLE)
  #define MB_BIT_LEN_MASK        0x7FFFu
  #define MB_BIT_WRITE_FULL_FLAG 0x8000u
#else
  #define MB_BIT_LEN_MASK        0xFFFFu
  #define MB_BIT_WRITE_FULL_FLAG 0u
#endif
#else
typedef uint8_t mb_bit_len_t;
#if defined(MB_USE_PACKED_TABLE)
  #define MB_BIT_LEN_MASK        0x7Fu
  #define MB_BIT_WRITE_FULL_FLAG 0x80u
#else
  #define MB_BIT_LEN_MASK        0xFFu
  #define MB_BIT_WRITE_FULL_FLAG 0u
#endif
#endif

#define MB_BIT_LEN_MAX ((uint16_t)MB_BIT_LEN_MASK)
#define MB_BIT_LEN_CHECKED(lenv) \
    ((uint16_t)((uint16_t)(lenv) + \
        (uint16_t)(0u * sizeof(char[((uint32_t)(lenv) <= (uint32_t)MB_BIT_LEN_MAX) ? 1 : -1]))))
#if defined(MB_USE_PACKED_TABLE)
  #define MB_BIT_PACK_LEN(lenv, wfullv) \
      ((mb_bit_len_t)(((uint16_t)(lenv) & MB_BIT_LEN_MASK) | \
                      ((wfullv) ? MB_BIT_WRITE_FULL_FLAG : 0u)))
  #define MB_BIT_WRITE_FULL_VALUE(lenv) \
      ((uint8_t)(((lenv) & MB_BIT_WRITE_FULL_FLAG) ? 1u : 0u))
#else
  #define MB_BIT_PACK_LEN(lenv, wfullv) \
      ((mb_bit_len_t)((uint16_t)(lenv) & MB_BIT_LEN_MASK))
  #define MB_BIT_WRITE_FULL_VALUE(lenv) \
      ((uint8_t)0u)
#endif
#define MB_BIT_LEN_VALUE(lenv) \
    ((uint16_t)((lenv) & MB_BIT_LEN_MASK))

#if defined(__cplusplus)
  #define MB_BIT_VALUE_HAS_BOOL 1
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 199901L)
  #include <stdbool.h>
  #define MB_BIT_VALUE_HAS_BOOL 1
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef union MbBitValue {
    uint8_t bytes[MB_LONGEST_BIT_TYPE_BYTES];
    uint8_t bit;
    uint8_t bits[MB_LONGEST_BIT_TYPE_BYTES];
    uint8_t u8;
#if (MB_LONGEST_BIT_TYPE_BYTES >= 2u)
    uint16_t u16;
#endif
#if (MB_LONGEST_BIT_TYPE_BYTES >= 4u)
    uint32_t u32;
#endif
#if (MB_LONGEST_BIT_TYPE_BYTES >= 8u)
    uint64_t u64;
#endif
#if defined(MB_BIT_VALUE_HAS_BOOL)
    bool b;
    bool bools[MB_LONGEST_BIT_TYPE_BYTES];
#endif
} MbBitValue;

#if defined(__cplusplus)
static_assert(sizeof(MbBitValue) == MB_LONGEST_BIT_TYPE_BYTES,
              "MbBitValue size must match MB_LONGEST_BIT_TYPE_BYTES");
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
_Static_assert(sizeof(MbBitValue) == MB_LONGEST_BIT_TYPE_BYTES,
               "MbBitValue size must match MB_LONGEST_BIT_TYPE_BYTES");
#else
typedef char mb_bit_value_size_must_match_config[
    (sizeof(MbBitValue) == MB_LONGEST_BIT_TYPE_BYTES) ? 1 : -1];
#endif

typedef int (*MbBitGetter)(uint16_t base_addr, uint16_t offset, MbBitValue* out, uint16_t bit_count, void* ctx);
typedef int (*MbBitSetter)(uint16_t base_addr, uint16_t offset, const MbBitValue* in, uint16_t bit_count, uint8_t is_validation_pass, void* ctx);
typedef int (*MbCoilValidator)(uint16_t addr, void* ctx, uint8_t value);

typedef struct MbCoilValidationContext {
    uint16_t descriptor_addr;
    uint16_t item_addr;
    uint16_t offset;
    uint8_t type;
    uint16_t bit_count;
    uint8_t value;
    void* user_ctx;
} MbCoilValidationContext;

typedef int (*MbCoilValueValidator)(const MbCoilValidationContext* ctx);

typedef enum {
    MB_COIL_VALIDATION_VALUE = 0,
    MB_COIL_VALIDATION_USER = 1,
    MB_COIL_VALIDATION_MASK = 2
} MbCoilValidationKind;

typedef union MbCoilValidationCallback {
    MbCoilValidator value;
    MbCoilValueValidator user;
    uint64_t mask;
#if defined(__cplusplus)
    MB_CPP_CONSTEXPR MbCoilValidationCallback() : value(NULL) {}
    MB_CPP_CONSTEXPR MbCoilValidationCallback(MbCoilValidator valuev) : value(valuev) {}
    MB_CPP_CONSTEXPR MbCoilValidationCallback(MbCoilValueValidator userv) : user(userv) {}
    MB_CPP_CONSTEXPR MbCoilValidationCallback(uint64_t maskv) : mask(maskv) {}
#endif
} MbCoilValidationCallback;

#if defined(MB_FEATURE_BIT_CALLBACKS)
  #define MB_COIL_CALLBACK_FIELDS \
    MbBitGetter get; \
    MbBitSetter set;
  #define MB_COIL_CALLBACK_INIT(getv, setv) , (getv), (setv)
  #define MB_DI_CALLBACK_FIELDS \
    MbBitGetter get;
  #define MB_DI_CALLBACK_INIT(getv) , (getv)
#else
  #define MB_COIL_CALLBACK_FIELDS
  #define MB_COIL_CALLBACK_INIT(getv, setv)
  #define MB_DI_CALLBACK_FIELDS
  #define MB_DI_CALLBACK_INIT(getv)
#endif

typedef enum {
    MB_BIT_TYPE_BOOL = 0,       /* one boolean-like byte per bit */
    MB_BIT_TYPE_BITFIELD8,      /* 8-bit scalar bitfield; array helpers may map scalar sequences */
    MB_BIT_TYPE_BITFIELD16,     /* 16-bit scalar bitfield; array helpers may map scalar sequences */
    MB_BIT_TYPE_BITFIELD32,     /* 32-bit scalar bitfield; array helpers may map scalar sequences */
    MB_BIT_TYPE_BITFIELD64      /* 64-bit scalar bitfield; array helpers may map scalar sequences */
} MbBitType;

#define MB_BIT_TYPE_SCALAR_BITS(typev) \
    ((uint16_t)(((typev) == MB_BIT_TYPE_BOOL) ? 1u : \
                (((typev) == MB_BIT_TYPE_BITFIELD8) ? 8u : \
                (((typev) == MB_BIT_TYPE_BITFIELD16) ? 16u : \
                (((typev) == MB_BIT_TYPE_BITFIELD32) ? 32u : \
                (((typev) == MB_BIT_TYPE_BITFIELD64) ? 64u : 0u))))))

#define MB_BIT_TYPE_SCALAR_BYTES(typev) \
    ((uint8_t)(MB_BIT_TYPE_SCALAR_BITS(typev) / 8u))
#define MB_BIT_TYPE_IS_ENABLED(typev) \
    ((uint8_t)(((typev) == MB_BIT_TYPE_BOOL) || \
               (MB_BIT_TYPE_SCALAR_BYTES(typev) != 0u && \
                MB_BIT_TYPE_SCALAR_BYTES(typev) <= MB_LONGEST_BIT_TYPE_BYTES)))

#define MB_BIT_ARRAY_BIT_LEN(typev, countv) \
    ((uint16_t)((uint16_t)(countv) * MB_BIT_TYPE_SCALAR_BITS((typev))))

#define MB_BIT_ARRAY_BIT_LEN_CHECKED(typev, arrayv, firstv, countv) \
    ((uint16_t)(MB_BIT_ARRAY_BIT_LEN((typev), (countv)) + \
        (uint16_t)(0u * sizeof(char[(MB_BIT_TYPE_SCALAR_BITS((typev)) > 0u) ? 1 : -1])) + \
        (uint16_t)(0u * sizeof(char[(MB_BIT_TYPE_IS_ENABLED((typev))) ? 1 : -1])) + \
        (uint16_t)(0u * sizeof(char[(((uint32_t)(countv) * (uint32_t)MB_BIT_TYPE_SCALAR_BITS((typev))) <= (uint32_t)MB_BIT_LEN_MAX) ? 1 : -1])) + \
        (uint16_t)(0u * sizeof(char[(((uint16_t)(firstv) + (uint16_t)(countv)) <= MB_ARRAY_ELEMS(arrayv)) ? 1 : -1]))))

typedef struct {
    uint16_t    addr;          /* Start address (coil index) */
    mb_bit_len_t len;          /* length; packed builds also store write-full flag here */
    uint8_t     type;          /* MbBitType storage */
#if !defined(MB_USE_PACKED_TABLE)
    uint8_t     write_full;    /* full-write policy for partial writes */
#endif
    const void* value_ptr;         /* Optional direct storage */
    MB_COIL_CALLBACK_FIELDS
} MbCoilItem;

typedef struct {
    uint16_t    addr;          /* Start address (discrete-input index) */
    mb_bit_len_t len;          /* Length in bits */
    uint8_t     type;          /* MbBitType storage */
    const void* value_ptr;         /* Optional direct storage */
    MB_DI_CALLBACK_FIELDS
} MbDiscreteInputItem;

typedef struct {
    uint16_t first_addr;
    uint16_t bit_count;
    mb_reg_access_t access;
} MbBitAccessRule;

typedef struct {
    uint16_t first_addr;
    uint16_t bit_count;
    uint8_t kind;
    MbCoilValidationCallback validate;
} MbCoilValidationRule;

#define MB_BIT_ACCESS_PACK(readv, writev) MB_REG_ACCESS_PACK((readv), (writev))
#define MB_BIT_ACCESS_READ(accessv) MB_REG_ACCESS_READ(accessv)
#define MB_BIT_ACCESS_WRITE(accessv) MB_REG_ACCESS_WRITE(accessv)

#define ABIT(first_addrv, bit_countv, readv, writev) \
    { (uint16_t)(first_addrv), (uint16_t)(bit_countv), MB_BIT_ACCESS_PACK((readv), (writev)) }

#if defined(__cplusplus)
  #define MB_COIL_VALIDATION_CALLBACK_VALUE(validatorv) \
      MbCoilValidationCallback((MbCoilValidator)(validatorv))
  #define MB_COIL_VALIDATION_CALLBACK_USER(validatorv) \
      MbCoilValidationCallback((MbCoilValueValidator)(validatorv))
  #define MB_COIL_VALIDATION_CALLBACK_MASK(maskv) \
      MbCoilValidationCallback((uint64_t)(maskv))
#else
  #define MB_COIL_VALIDATION_CALLBACK_VALUE(validatorv) \
      { .value = (MbCoilValidator)(validatorv) }
  #define MB_COIL_VALIDATION_CALLBACK_USER(validatorv) \
      { .user = (MbCoilValueValidator)(validatorv) }
  #define MB_COIL_VALIDATION_CALLBACK_MASK(maskv) \
      { .mask = (uint64_t)(maskv) }
#endif

#define VCOIL(first_addrv, bit_countv, validatorv) \
    { (uint16_t)(first_addrv), (uint16_t)(bit_countv), (uint8_t)MB_COIL_VALIDATION_VALUE, \
      MB_COIL_VALIDATION_CALLBACK_VALUE((validatorv)) }

#define VCOIL_USER(first_addrv, bit_countv, validatorv) \
    { (uint16_t)(first_addrv), (uint16_t)(bit_countv), (uint8_t)MB_COIL_VALIDATION_USER, \
      MB_COIL_VALIDATION_CALLBACK_USER((validatorv)) }

#define VCOIL_MASK(first_addrv, bit_countv, maskv) \
    { (uint16_t)(first_addrv), (uint16_t)(bit_countv), (uint8_t)MB_COIL_VALIDATION_MASK, \
      MB_COIL_VALIDATION_CALLBACK_MASK((maskv)) }

#define MB_BIT_PP_CAT_(a, b) a##b
#define MB_BIT_PP_CAT(a, b) MB_BIT_PP_CAT_(a, b)
#define MB_BIT_PP_NARG_( \
    _1, _2, _3, _4, _5, _6, _7, _8, _9, _10, N, ...) N
#define MB_BIT_PP_NARG(...) \
    MB_BIT_PP_NARG_(__VA_ARGS__, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0)

#if defined(MB_USE_PACKED_TABLE)
#define MB_COIL_INIT_FIELDS(addr, len, type, value_ptr, wfull) \
        (addr), \
        MB_BIT_PACK_LEN(MB_BIT_LEN_CHECKED(len), (wfull)), \
        (uint8_t)(type), \
        (value_ptr)
#else
#define MB_COIL_INIT_FIELDS(addr, len, type, value_ptr, wfull) \
        (addr), \
        MB_BIT_PACK_LEN(MB_BIT_LEN_CHECKED(len), (wfull)), \
        (uint8_t)(type), \
        (uint8_t)((wfull) ? 1u : 0u), \
        (value_ptr)
#endif

#define MB_COIL_INIT(addr, len, type, value_ptr, get, set, wfull) \
    { \
        MB_COIL_INIT_FIELDS((addr), (len), (type), (value_ptr), (wfull)) \
        MB_COIL_CALLBACK_INIT((get), (set)) \
    }

#define MB_COIL_4(addr, len, type, value_ptr) \
    MB_COIL_INIT((addr), (len), (type), (value_ptr), NULL, NULL, 0u)

#if defined(MB_FEATURE_BIT_CALLBACKS)
  #define MB_COIL_6(addr, len, type, value_ptr, get, set) \
      MB_COIL_INIT((addr), (len), (type), (value_ptr), (get), (set), 0u)
#else
  #define MB_COIL_6(addr, len, type, value_ptr, get, set) \
      MB_ERROR_COIL_CALLBACKS_REQUIRE_MB_FEATURE_BIT_CALLBACKS
#endif

#define COIL(...) \
    MB_BIT_PP_CAT(MB_COIL_, MB_BIT_PP_NARG(__VA_ARGS__))(__VA_ARGS__)

#define MB_COIL_F_5(addr, len, type, value_ptr, wfull) \
    MB_COIL_INIT((addr), (len), (type), (value_ptr), NULL, NULL, (wfull))

#if defined(MB_FEATURE_BIT_CALLBACKS)
  #define MB_COIL_F_7(addr, len, type, value_ptr, get, set, wfull) \
      MB_COIL_INIT((addr), (len), (type), (value_ptr), (get), (set), (wfull))
#else
  #define MB_COIL_F_7(addr, len, type, value_ptr, get, set, wfull) \
      MB_ERROR_COIL_CALLBACKS_REQUIRE_MB_FEATURE_BIT_CALLBACKS
#endif

#define COIL_F(...) \
    MB_BIT_PP_CAT(MB_COIL_F_, MB_BIT_PP_NARG(__VA_ARGS__))(__VA_ARGS__)

#define COIL_A(addr, type, array, count) \
    MB_COIL_INIT((addr), MB_BIT_ARRAY_BIT_LEN_CHECKED((type), (array), 0u, (count)), (type), &((array)[0]), NULL, NULL, 0u)

#define COIL_A_FROM(addr, type, array, first, count) \
    MB_COIL_INIT((addr), MB_BIT_ARRAY_BIT_LEN_CHECKED((type), (array), (first), (count)), (type), &((array)[first]), NULL, NULL, 0u)

#define COIL_A_F(addr, type, array, count, wfull) \
    MB_COIL_INIT((addr), MB_BIT_ARRAY_BIT_LEN_CHECKED((type), (array), 0u, (count)), (type), &((array)[0]), NULL, NULL, (wfull))

#define COIL_A_F_FROM(addr, type, array, first, count, wfull) \
    MB_COIL_INIT((addr), MB_BIT_ARRAY_BIT_LEN_CHECKED((type), (array), (first), (count)), (type), &((array)[first]), NULL, NULL, (wfull))

#define MB_DI_INIT(addr, len, type, value_ptr, get) \
    { \
        (addr), \
        MB_BIT_PACK_LEN(MB_BIT_LEN_CHECKED(len), 0u), \
        (uint8_t)(type), \
        (value_ptr) \
        MB_DI_CALLBACK_INIT((get)) \
    }

#define MB_DI_4(addr, len, type, value_ptr) \
    MB_DI_INIT((addr), (len), (type), (value_ptr), NULL)

#if defined(MB_FEATURE_BIT_CALLBACKS)
  #define MB_DI_5(addr, len, type, value_ptr, get) \
      MB_DI_INIT((addr), (len), (type), (value_ptr), (get))
#else
  #define MB_DI_5(addr, len, type, value_ptr, get) \
      MB_ERROR_DI_CALLBACKS_REQUIRE_MB_FEATURE_BIT_CALLBACKS
#endif

#define DI(...) \
    MB_BIT_PP_CAT(MB_DI_, MB_BIT_PP_NARG(__VA_ARGS__))(__VA_ARGS__)

#define DI_A(addr, type, array, count) \
    MB_DI_INIT((addr), MB_BIT_ARRAY_BIT_LEN_CHECKED((type), (array), 0u, (count)), (type), &((array)[0]), NULL)

#define DI_A_FROM(addr, type, array, first, count) \
    MB_DI_INIT((addr), MB_BIT_ARRAY_BIT_LEN_CHECKED((type), (array), (first), (count)), (type), &((array)[first]), NULL)

#define MB_BIT_ITEM_ADDR(it) \
    ((it).addr)

#define MB_BIT_ITEM_LEN(it) \
    MB_BIT_LEN_VALUE((it).len)

#define MB_BIT_ITEM_TYPE(it) \
    ((MbBitType)((it).type))

#define MB_BIT_ITEM_VALUE_PTR(it) \
    ((it).value_ptr)

#if defined(MB_USE_PACKED_TABLE)
#define MB_BIT_ITEM_WRITE_FULL(it) \
    MB_BIT_WRITE_FULL_VALUE((it).len)
#else
#define MB_BIT_ITEM_WRITE_FULL(it) \
    ((uint8_t)((it).write_full ? 1u : 0u))
#endif

#define MB_BIT_ITEM_READ_ACC(it) \
    ((MbAccessLevel)0u)

#define MB_BIT_ITEM_WRITE_ACC(it) \
    ((MbAccessLevel)0u)

#define MB_BIT_ITEM_GETTER(it) \
    ((MbBitGetter)NULL)
#if defined(MB_FEATURE_BIT_CALLBACKS)
#undef MB_BIT_ITEM_GETTER
#define MB_BIT_ITEM_GETTER(it) \
    ((it).get)
#endif

#define MB_BIT_ITEM_SETTER(it) \
    ((MbBitSetter)NULL)
#if defined(MB_FEATURE_BIT_CALLBACKS)
#undef MB_BIT_ITEM_SETTER
#define MB_BIT_ITEM_SETTER(it) \
    ((it).set)
#endif

#define MB_COIL_ITEM_ADDR(it) MB_BIT_ITEM_ADDR(it)
#define MB_COIL_ITEM_LEN(it) MB_BIT_ITEM_LEN(it)
#define MB_COIL_ITEM_TYPE(it) MB_BIT_ITEM_TYPE(it)
#define MB_COIL_ITEM_VALUE_PTR(it) MB_BIT_ITEM_VALUE_PTR(it)
#define MB_COIL_ITEM_WRITE_FULL(it) MB_BIT_ITEM_WRITE_FULL(it)
#define MB_COIL_ITEM_GETTER(it) MB_BIT_ITEM_GETTER(it)
#define MB_COIL_ITEM_SETTER(it) MB_BIT_ITEM_SETTER(it)

#define MB_DI_ITEM_ADDR(it) \
    ((it).addr)

#define MB_DI_ITEM_LEN(it) \
    MB_BIT_LEN_VALUE((it).len)

#define MB_DI_ITEM_TYPE(it) \
    ((MbBitType)((it).type))

#define MB_DI_ITEM_VALUE_PTR(it) \
    ((it).value_ptr)

#define MB_DI_ITEM_GETTER(it) \
    ((MbBitGetter)NULL)
#if defined(MB_FEATURE_BIT_CALLBACKS)
#undef MB_DI_ITEM_GETTER
#define MB_DI_ITEM_GETTER(it) \
    ((it).get)
#endif

#ifdef __cplusplus
} /* extern "C" */
#endif

#include "mb_bit_field.h"

#endif /* MB_BIT_ITEM_H */
