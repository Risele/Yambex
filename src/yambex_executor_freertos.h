#ifndef YAMBEX_EXECUTOR_FREERTOS_H
#define YAMBEX_EXECUTOR_FREERTOS_H
#include "yambex_executor.h"
#include "yambex/mb_config.h"
#if defined(MB_FEATURE_EXECUTOR_FREERTOS)
#include "FreeRTOS.h"
#include "queue.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Include/compile only when the product selects FreeRTOS. Static storage is
 * application-owned. Task-context send/receive with zero blocking time. */
int mbExecutorFreeRtosQueue(MbExecutorQueue *out,StaticQueue_t *control,
                           uint8_t *storage,size_t storage_size,UBaseType_t depth);
#ifdef __cplusplus
}
#endif
#endif
#endif
