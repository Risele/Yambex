/* Task context only. One initialized object shared by consumers/producers.
 * Do not copy/reinitialize it while in use. Never acquire it twice in one
 * request via both MbWriteGuard and a request/data hook.
 * Zero-wait refusal does NOT make the caller a blocked mutex waiter and
 * therefore does not itself trigger priority inheritance. See README.md.
 */
#include "mb_freertos_mutex.h"
bool mbExampleFreeRtosMutexInit(MbExampleFreeRtosMutex *m)
{
    if(!m) return false;
    m->handle=xSemaphoreCreateMutexStatic(&m->storage);
    return m->handle!=NULL;
}
uint8_t mbExampleFreeRtosTryLock(void *ctx)
{
    MbExampleFreeRtosMutex *m=(MbExampleFreeRtosMutex *)ctx;
    return (uint8_t)(m && m->handle && xSemaphoreTake(m->handle,0)==pdTRUE);
}
bool mbExampleFreeRtosMasterTryLock(void *ctx)
{
    return mbExampleFreeRtosTryLock(ctx)!=0;
}
void mbExampleFreeRtosUnlock(void *ctx)
{
    MbExampleFreeRtosMutex *m=(MbExampleFreeRtosMutex *)ctx;
    if(m && m->handle) {
        BaseType_t released=xSemaphoreGive(m->handle);
        configASSERT(released==pdTRUE);
        (void)released;
    }
}
