/**
 * @file mb_access_level.h
 * @brief Runtime access-level scalar type and helpers.
 *
 * Descriptor access metadata lives in MbRegAccessRule[] / MbBitAccessRule[]
 * tables. This header only defines the scalar type used for runtime access
 * levels and rule-table packing/unpacking.
 */

#ifndef MB_ACCESS_LEVEL_H
#define MB_ACCESS_LEVEL_H

#include <stdint.h>

#if (MB_ACCESS_LEVEL_MAX <= 0xFFu)
typedef uint8_t MbAccessLevel;
#else
typedef uint16_t MbAccessLevel;
#endif

#define MB_ACCESS_LEVEL_READ_ONLY 0x0Fu

#if !defined(RO)
  #define RO MB_ACCESS_LEVEL_READ_ONLY
#endif

#if !defined(ReadOnly)
  #define ReadOnly MB_ACCESS_LEVEL_READ_ONLY
#endif

#define MB_ACCESS_LEVEL_CLAMP(value) \
    ((uint32_t)(((value) > MB_ACCESS_LEVEL_MAX) ? MB_ACCESS_LEVEL_MAX : (value)))

#define MB_ACCESS_READ_LEVEL_IS_VALID(value) \
    ((uint8_t)((uint32_t)(value) <= (uint32_t)MB_ACCESS_LEVEL_MAX))

#define MB_ACCESS_WRITE_LEVEL_IS_READ_ONLY(value) \
    ((uint8_t)((uint32_t)(value) == (uint32_t)MB_ACCESS_LEVEL_READ_ONLY))

#define MB_ACCESS_WRITE_LEVEL_IS_VALID(value) \
    ((uint8_t)(MB_ACCESS_READ_LEVEL_IS_VALID(value) || MB_ACCESS_WRITE_LEVEL_IS_READ_ONLY(value)))

#endif /* MB_ACCESS_LEVEL_H */
