/* Field projections of an array of structures into ordinary register rows.
 * Included by mb_register_item.h after its scalar/table macros.
 */
#ifndef MB_REGISTER_FIELD_H
#define MB_REGISTER_FIELD_H

#include "mb_pp_repeat.h"

#include "mb_field_checks.h"

/* Check before narrowing. Each emitted row has its own native pointer and length.
 * first/address may be integer constant expressions; count is a PP decimal token.
 * The writable check is unevaluated and rejects const fields in holding maps.
 */
#define MB_FIELD_ADDRESS(index, addr, type, array, field, first) \
    ((uint16_t)((uintmax_t)(addr) + (uintmax_t)(index) * MB_FIELD_TYPE_WORDS(type) + \
        MB_FIELD_CHECK(MB_FIELD_TYPE_WORDS(type) > 0u) + \
        MB_FIELD_CHECK(sizeof((array)[0].field) == MB_FIELD_NATIVE_BYTES(type)) + \
        MB_FIELD_CHECK(sizeof((array)[0].field) <= MB_LONGEST_TYPE_BYTES) + \
        MB_FIELD_CHECK(2u * MB_FIELD_TYPE_WORDS(type) <= MB_LONGEST_TYPE_BYTES) + \
        MB_FIELD_TYPE_CHECK(type, (array)[0].field) + \
        MB_FIELD_CHECK((uintmax_t)(first) < MB_FIELD_ARRAY_COUNT(array)) + \
        MB_FIELD_CHECK((uintmax_t)(index) < MB_FIELD_ARRAY_COUNT(array) - (uintmax_t)(first)) + \
        MB_FIELD_CHECK((uintmax_t)(addr) <= UINT16_MAX) + \
        MB_FIELD_CHECK(((uintmax_t)(index) + 1u) * MB_FIELD_TYPE_WORDS(type) <= \
                       (uintmax_t)UINT16_MAX + 1u - (uintmax_t)(addr))))

#define MB_FIELD_HREG(index, addr, type, array, field, first, wfull) \
    MB_HREG_INIT((MB_FIELD_ADDRESS(index, addr, type, array, field, first) + \
                  0u * sizeof(((array)[0].field = (array)[0].field))), \
                 MB_FIELD_TYPE_WORDS(type), type, &((array)[(first) + (index)].field), \
                 NULL, NULL, wfull)
#define MB_FIELD_IREG(index, addr, type, array, field, first, ignored) \
    MB_IREG_INIT(MB_FIELD_ADDRESS(index, addr, type, array, field, first), \
                 MB_FIELD_TYPE_WORDS(type), type, &((array)[(first) + (index)].field), NULL)

/* Public forms. Expands to count ordinary comma-separated descriptors.
 * Built-in scalars and registered native objects; nested fields are supported.
 * type must be an MB_TYPE_* symbol or a macro alias expanding to one.
 * count: 1..256, e.g. 6 or a macro expanding to 6, not 6u/(6)/sizeof/enum.
 * array: actual fixed-size array with static lifetime, never a pointer.
 * first/addr: nonnegative integer constant expressions; bounds checked above.
 */
#define HREG_FIELD_A(addr, type, array, field, count) \
    HREG_FIELD_A_FROM(addr, type, array, field, 0u, count)
#define HREG_FIELD_A_FROM(addr, type, array, field, first, count) \
    MB_PP_REPEAT(count, MB_FIELD_HREG, addr, type, array, field, first, 0u)
#define HREG_FIELD_A_F(addr, type, array, field, count, wfull) \
    HREG_FIELD_A_F_FROM(addr, type, array, field, 0u, count, wfull)
#define HREG_FIELD_A_F_FROM(addr, type, array, field, first, count, wfull) \
    MB_PP_REPEAT(count, MB_FIELD_HREG, addr, type, array, field, first, wfull)
#define IREG_FIELD_A(addr, type, array, field, count) \
    IREG_FIELD_A_FROM(addr, type, array, field, 0u, count)
#define IREG_FIELD_A_FROM(addr, type, array, field, first, count) \
    MB_PP_REPEAT(count, MB_FIELD_IREG, addr, type, array, field, first, 0u)

#endif /* MB_REGISTER_FIELD_H */
