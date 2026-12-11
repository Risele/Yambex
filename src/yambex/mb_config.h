#pragma once

/* Optional application-wide overlay. The selected header must include
 * <yambex_config.h> first, then override defaults with #undef/#define. Loading
 * it here ensures every library/application translation unit sees the same
 * configuration when the same build flag is used.
 */
#if defined(YAMBEX_PROJECT_CONFIG_HEADER)
#define MB_PROJECT_CONFIG_HEADER_STRINGIFY_(value) #value
#define MB_PROJECT_CONFIG_HEADER_STRINGIFY(value) MB_PROJECT_CONFIG_HEADER_STRINGIFY_(value)
#include MB_PROJECT_CONFIG_HEADER_STRINGIFY(YAMBEX_PROJECT_CONFIG_HEADER)
#undef MB_PROJECT_CONFIG_HEADER_STRINGIFY
#undef MB_PROJECT_CONFIG_HEADER_STRINGIFY_
#if !defined(YAMBEX_DEFAULT_CONFIG_INCLUDED)
#error "YAMBEX_PROJECT_CONFIG_HEADER must include <yambex_config.h> before overriding defaults"
#endif
#endif

/* Load the application type manifest before library defaults. Besides type
 * declarations, the project header may set MB_LONGEST_TYPE_BYTES. The header
 * must be self-contained and protected by its own include guard.
 */
#if defined(YAMBEX_USER_TYPES_HEADER) && !defined(YAMBEX_USER_TYPES)
#define MB_USER_TYPES_HEADER_STRINGIFY_(value) #value
#define MB_USER_TYPES_HEADER_STRINGIFY(value) MB_USER_TYPES_HEADER_STRINGIFY_(value)
#include MB_USER_TYPES_HEADER_STRINGIFY(YAMBEX_USER_TYPES_HEADER)
#undef MB_USER_TYPES_HEADER_STRINGIFY
#undef MB_USER_TYPES_HEADER_STRINGIFY_
#endif

#include "../yambex_config.h"
/* Load master settings for EVERY translation unit, including shared CRC and
 * slave files. The master overlay has precedence over the legacy project one.
 */
#if defined(YAMBEX_MASTER_CONFIG_HEADER)
#define MB_MASTER_HEADER_STR_(value) #value
#define MB_MASTER_HEADER_STR(value) MB_MASTER_HEADER_STR_(value)
#include MB_MASTER_HEADER_STR(YAMBEX_MASTER_CONFIG_HEADER)
#undef MB_MASTER_HEADER_STR
#undef MB_MASTER_HEADER_STR_
#if !defined(YAMBEX_MASTER_DEFAULT_CONFIG_INCLUDED)
#error "YAMBEX_MASTER_CONFIG_HEADER must include <yambex_master_config.h> first"
#endif
#endif
#include "../yambex_master_config.h"
#include "mb_config_internal.h"
