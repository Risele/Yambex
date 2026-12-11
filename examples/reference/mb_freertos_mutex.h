#ifndef MB_EXAMPLE_FREERTOS_MUTEX_H
#define MB_EXAMPLE_FREERTOS_MUTEX_H
#include <stdbool.h>
#include <stdint.h>
#include "FreeRTOS.h"
#include "semphr.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {StaticSemaphore_t storage;SemaphoreHandle_t handle;} MbExampleFreeRtosMutex;
bool mbExampleFreeRtosMutexInit(MbExampleFreeRtosMutex *);
uint8_t mbExampleFreeRtosTryLock(void *);
bool mbExampleFreeRtosMasterTryLock(void *);
void mbExampleFreeRtosUnlock(void *);
#ifdef __cplusplus
}
#endif
#endif
