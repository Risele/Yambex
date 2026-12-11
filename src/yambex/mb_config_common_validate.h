#ifndef MB_CONFIG_COMMON_VALIDATE_H
#define MB_CONFIG_COMMON_VALIDATE_H
#include "mb_config.h"
/* Shared wire representation and workspace limits, independent of either role. */
#define MB_CFG_STRINGIFY_IMPL(x) #x
#define MB_CFG_STRINGIFY(x) MB_CFG_STRINGIFY_IMPL(x)
#define MB_CFG_REQUIRE_EMPTY_DEFINE(name) \
    typedef char mb_cfg_require_empty_##name[(sizeof(MB_CFG_STRINGIFY(name)) == 1u) ? 1 : -1]
#if defined(MB_CRC_LOOKUP_TABLE)
MB_CFG_REQUIRE_EMPTY_DEFINE(MB_CRC_LOOKUP_TABLE);
#endif
#if defined(MB_EXPECT_BIG_ENDIAN)
MB_CFG_REQUIRE_EMPTY_DEFINE(MB_EXPECT_BIG_ENDIAN);
#endif
#if defined(MB_8BIT_IN_HIGH_BYTE)
MB_CFG_REQUIRE_EMPTY_DEFINE(MB_8BIT_IN_HIGH_BYTE);
#endif
#if defined(MB_STRING_SWAP_BYTES_IN_WORDS)
MB_CFG_REQUIRE_EMPTY_DEFINE(MB_STRING_SWAP_BYTES_IN_WORDS);
#endif
#if (MB_LONGEST_TYPE_BYTES < 2u)
  #error "MB_LONGEST_TYPE_BYTES must be at least 2"
#endif
#if (MB_LONGEST_BIT_TYPE_BYTES != 1u) && (MB_LONGEST_BIT_TYPE_BYTES != 2u) && \
    (MB_LONGEST_BIT_TYPE_BYTES != 4u) && (MB_LONGEST_BIT_TYPE_BYTES != 8u)
  #error "MB_LONGEST_BIT_TYPE_BYTES must be 1, 2, 4, or 8"
#endif
#if (MB_STRING_PAD_CHAR < 0) || (MB_STRING_PAD_CHAR > 0xffu)
  #error "MB_STRING_PAD_CHAR must fit in uint8_t"
#endif
#undef MB_CFG_REQUIRE_EMPTY_DEFINE
#undef MB_CFG_STRINGIFY
#undef MB_CFG_STRINGIFY_IMPL
#endif
