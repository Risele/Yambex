#include "yambex_executor.h"
#include "yambex/mb_master_config.h"
#if defined(MB_FEATURE_EXECUTOR_FREERTOS)
#include "yambex_executor_freertos.h"
static bool send_job(void *queue,const MbExecutorJob *job)
{return xQueueSend((QueueHandle_t)queue,job,0)==pdPASS;}
static bool receive_job(void *queue,MbExecutorJob *job)
{return xQueueReceive((QueueHandle_t)queue,job,0)==pdPASS;}
int mbExecutorFreeRtosQueue(MbExecutorQueue *out,StaticQueue_t *control,
                           uint8_t *storage,size_t size,UBaseType_t depth)
{
    QueueHandle_t queue;
    if(!out || !control || !storage || !depth || (size_t)depth>size/sizeof(MbExecutorJob)) return -1;
    queue=xQueueCreateStatic(depth,(UBaseType_t)sizeof(MbExecutorJob),storage,control);
    if(!queue) return -1;
    out->ctx=(void *)queue;out->send=send_job;out->receive=receive_job;return 0;
}

#endif
