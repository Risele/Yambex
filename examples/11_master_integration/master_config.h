#ifndef YAMBEX_MASTER_EXAMPLE_CONFIG_H
#define YAMBEX_MASTER_EXAMPLE_CONFIG_H
#include <yambex_config.h>
/* Compatibility wrapper for the existing example build command. */
#include "master_options.h"
#define MB_FEATURE_EXECUTOR
#define MB_ENABLE_TCP
/* Add MB_FEATURE_EXECUTOR_FREERTOS in the product profile for that adapter. */
#endif
