#ifndef EXAMPLE_STATIC_MAP_CONFIG_H
#define EXAMPLE_STATIC_MAP_CONFIG_H
#include <yambex_config.h>
/* Optional when every map is compiled as constant C++11:
 * #define MB_STATIC_MAP_ONLY
 * The same map source also supports C99 with the ordinary builder. */
#define MB_FEATURE_POST_WRITE_HOOKS
#define MB_FEATURE_BROADCAST_RANGES
#endif
