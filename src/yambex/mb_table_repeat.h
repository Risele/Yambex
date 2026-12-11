/* Compile-time table expansion; no runtime storage or processing changes. */
#ifndef MB_TABLE_REPEAT_H
#define MB_TABLE_REPEAT_H

#include <stdint.h>
#include "mb_pp_repeat.h"

#define MB_TABLE_REPEAT_CHECK(condition) (0u * sizeof(char[(condition) ? 1 : -1]))
/* Bounds are checked before the underlying rule narrows to uint16_t.
 * With addr/width/step each bounded by UINT16_MAX, index<=255 cannot overflow
 * uintmax_t. Overlap/order between calls is still checked by mbBuildMap().
 */
#define MB_TABLE_REPEAT_ADDRESS(index, addr, width, step) \
    ((uint16_t)((uintmax_t)(addr) + (uintmax_t)(index) * (uintmax_t)(step) + \
        MB_TABLE_REPEAT_CHECK((uintmax_t)(addr) <= UINT16_MAX) + \
        MB_TABLE_REPEAT_CHECK((uintmax_t)(width) > 0u && (uintmax_t)(width) <= UINT16_MAX) + \
        MB_TABLE_REPEAT_CHECK((uintmax_t)(step) > 0u && (uintmax_t)(step) <= UINT16_MAX) + \
        MB_TABLE_REPEAT_CHECK((uintmax_t)(index) * (uintmax_t)(step) + (uintmax_t)(width) <= \
                              (uintmax_t)UINT16_MAX + 1u - (uintmax_t)(addr))))
#define MB_TABLE_REPEAT_RULE(index, rule, addr, width, step, ...) \
    rule(MB_TABLE_REPEAT_ADDRESS(index, addr, width, step), (width), __VA_ARGS__)
#define MB_TABLE_REPEAT_RANGE(index, rule, addr, width, step) \
    rule(MB_TABLE_REPEAT_ADDRESS(index, addr, width, step), (width))

/* Public API. count is a decimal token 1..256, or a macro expanding to one.
 * All forms emit comma-separated rows; append a comma just as for a single row.
 * MB_TABLE_REPEAT calls row(index, ...) for index 0..count-1. Pass at least one
 * extra argument (0u if unused). No validation of custom row contents is added.
 * MB_RULE_REPEAT works with address/length rules having >=1 further argument:
 * AREG, ABIT, VREG*, VCOIL*, MB_REG_POST_WRITE, MB_COIL_POST_WRITE.
 * MB_RANGE_REPEAT works with two-argument rules: MB_BROADCAST_REG/COIL.
 * width/step use Modbus addresses, not bytes or structure indices. They and addr
 * must be integer constant expressions. Feature switches remain authoritative.
 * Nested repeats are unsupported. For per-index contexts use MB_TABLE_REPEAT.
 */
#define MB_TABLE_REPEAT(count, row, ...) MB_PP_REPEAT(count, row, __VA_ARGS__)
#define MB_RULE_REPEAT(count, rule, addr, width, step, ...) \
    MB_PP_REPEAT(count, MB_TABLE_REPEAT_RULE, rule, addr, width, step, __VA_ARGS__)
#define MB_RANGE_REPEAT(count, rule, addr, width, step) \
    MB_PP_REPEAT(count, MB_TABLE_REPEAT_RANGE, rule, addr, width, step)

#endif /* MB_TABLE_REPEAT_H */
