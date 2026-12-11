#pragma once

#include <assert.h>
#include "mb_config.h"
#include "mb_config_validate.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Runtime endian detection.
 * Returns 1 if BIG endian, 0 if LITTLE endian.
 */
static inline unsigned MB_RuntimeIsBigEndian(void)
{
    union {
        unsigned short u16;
        unsigned char  b[2];
    } u;

    u.u16 = 0x0102u;
    return (u.b[0] == 0x01u) ? 1u : 0u;
}

/* Must be called unconditionally during library init.
 *
 * Expected endianness is defined as:
 *   - MB_EXPECT_BIG_ENDIAN defined   => expected BIG endian
 *   - MB_EXPECT_BIG_ENDIAN undefined => expected LITTLE endian
 *
 * On mismatch: standard assert() is triggered.
 */
static inline void MB_CheckEndian(void)
{
    const unsigned runtimeBE = MB_RuntimeIsBigEndian();

#if defined(MB_EXPECT_BIG_ENDIAN)
    const unsigned expectedBE = 1u;
#else
    const unsigned expectedBE = 0u;
#endif

    assert(runtimeBE == expectedBE);
    (void)runtimeBE;
    (void)expectedBE;
}

#ifdef __cplusplus
} /* extern "C" */
#endif
