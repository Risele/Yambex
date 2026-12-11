/* Included by mb_bit_item.h; shared field checks come from mb_register_field.h. */
#ifndef MB_BIT_FIELD_H
#define MB_BIT_FIELD_H

#define MB_BIT_FIELD_NATIVE_BYTES(type) \
    ((type) == MB_BIT_TYPE_BOOL ? 1u : MB_BIT_TYPE_SCALAR_BYTES(type))
#define MB_BIT_FIELD_KIND(type) \
    ((type) == MB_BIT_TYPE_BITFIELD8 ? 1 : \
     (type) == MB_BIT_TYPE_BITFIELD16 ? 3 : \
     (type) == MB_BIT_TYPE_BITFIELD32 ? 5 : \
     (type) == MB_BIT_TYPE_BITFIELD64 ? 8 : 0)
#if defined(MB_FIELD_NATIVE_KIND)
/* BOOL permits bool or uint8_t; masks require the matching unsigned scalar. */
#define MB_BIT_FIELD_TYPE_CHECK(type, value) \
    MB_FIELD_CHECK((type) == MB_BIT_TYPE_BOOL ? MB_FIELD_IS_BOOL(value) : \
        (MB_BIT_FIELD_KIND(type) != 0 && MB_BIT_FIELD_KIND(type) == MB_FIELD_NATIVE_KIND(value)))
#else
#define MB_BIT_FIELD_TYPE_CHECK(type, value) 0u
#endif

#define MB_BIT_FIELD_ADDRESS(index, addr, type, array, field, first) \
    ((uint16_t)((uintmax_t)(addr) + (uintmax_t)(index) * MB_BIT_TYPE_SCALAR_BITS(type) + \
        MB_FIELD_CHECK(MB_BIT_TYPE_SCALAR_BITS(type) > 0u) + \
        MB_FIELD_CHECK(MB_BIT_TYPE_IS_ENABLED(type)) + \
        MB_FIELD_CHECK(sizeof((array)[0].field) == MB_BIT_FIELD_NATIVE_BYTES(type)) + \
        MB_BIT_FIELD_TYPE_CHECK(type, (array)[0].field) + \
        MB_FIELD_CHECK((uintmax_t)(first) < MB_FIELD_ARRAY_COUNT(array)) + \
        MB_FIELD_CHECK((uintmax_t)(index) < MB_FIELD_ARRAY_COUNT(array) - (uintmax_t)(first)) + \
        MB_FIELD_CHECK((uintmax_t)(addr) <= UINT16_MAX) + \
        MB_FIELD_CHECK(((uintmax_t)(index) + 1u) * MB_BIT_TYPE_SCALAR_BITS(type) <= \
                       (uintmax_t)UINT16_MAX + 1u - (uintmax_t)(addr))))

#define MB_FIELD_COIL(index, addr, type, array, field, first, wfull) \
    MB_COIL_INIT((MB_BIT_FIELD_ADDRESS(index, addr, type, array, field, first) + \
                  0u * sizeof(((array)[0].field = (array)[0].field))), \
                 MB_BIT_TYPE_SCALAR_BITS(type), type, &((array)[(first) + (index)].field), \
                 NULL, NULL, wfull)
#define MB_FIELD_DI(index, addr, type, array, field, first, ignored) \
    MB_DI_INIT(MB_BIT_FIELD_ADDRESS(index, addr, type, array, field, first), \
               MB_BIT_TYPE_SCALAR_BITS(type), type, &((array)[(first) + (index)].field), NULL)

/* Each call emits count ordinary descriptors. count: a decimal token 1..256.
 * array must be a fixed-size array; first/addr are nonnegative integer constants.
 * BOOL selects one bool/uint8_t field. BITFIELD8/16/32/64 selects a whole unsigned
 * scalar, NOT one chosen bit. C bit-fields cannot be addressed. _F applies to
 * each scalar separately. No copies, locking or callback functions are added.
 */
#define COIL_FIELD_A(addr, type, array, field, count) \
    COIL_FIELD_A_FROM(addr, type, array, field, 0u, count)
#define COIL_FIELD_A_FROM(addr, type, array, field, first, count) \
    MB_PP_REPEAT(count, MB_FIELD_COIL, addr, type, array, field, first, 0u)
#define COIL_FIELD_A_F(addr, type, array, field, count, wfull) \
    COIL_FIELD_A_F_FROM(addr, type, array, field, 0u, count, wfull)
#define COIL_FIELD_A_F_FROM(addr, type, array, field, first, count, wfull) \
    MB_PP_REPEAT(count, MB_FIELD_COIL, addr, type, array, field, first, wfull)
#define DI_FIELD_A(addr, type, array, field, count) \
    DI_FIELD_A_FROM(addr, type, array, field, 0u, count)
#define DI_FIELD_A_FROM(addr, type, array, field, first, count) \
    MB_PP_REPEAT(count, MB_FIELD_DI, addr, type, array, field, first, 0u)

#endif /* MB_BIT_FIELD_H */
