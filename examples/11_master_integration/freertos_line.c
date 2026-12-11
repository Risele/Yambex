#include "freertos_line.h"
#if defined(MB_FEATURE_EXECUTOR_FREERTOS) && defined(MB_FEATURE_MASTER_GROUPS)
/* One line may have several producers, but one executor owner. No task is
 * created here. UART reconfiguration and DMA event storage belong to product. */
int exampleFreeRtosLineInit(ExampleFreeRtosLine *line,ExampleGroup *groups,uint16_t count)
{
    MbExecutorQueue queue;
    if(!line || !groups || !count)return -1;
    if(mbExecutorFreeRtosQueue(&queue,&line->control,line->storage,sizeof(line->storage),8))return -1;
    return exampleLineInit(&line->owner,queue,groups,count);
}

/* Second small protocol: application sends 0x55 and recognizes 0xAA.
 * It is NOT DiBUS. The product supplies the actual second protocol handler. */
static MbExecutorStatus probe_start(void *ctx,uint32_t now)
{
    ExampleProbe *p=(ExampleProbe *)ctx;p->started_us=now;p->answer=false;p->cancelled=false;
    p->failed=!p->send(p->port,0x55);return MB_EXEC_WAIT;
}
static MbExecutorStatus probe_poll(void *ctx,uint32_t now)
{
    ExampleProbe *p=(ExampleProbe *)ctx;
    if((uint32_t)(now-p->started_us)>=30000u && !p->answer && !p->failed) {p->failed=true;p->abort(p->port);}
    if(!p->released(p->port))return MB_EXEC_WAIT;
    if(p->cancelled)return MB_EXEC_CANCELLED;
    if(p->failed)return MB_EXEC_FAILED;
    return p->answer?MB_EXEC_DONE:MB_EXEC_WAIT;
}
static void probe_event(void *ctx,const void *event)
{ExampleProbe *p=(ExampleProbe *)ctx;if(*(const uint8_t *)event==0xaa)p->answer=true;}
static void probe_cancel(void *ctx,uint32_t now)
{ExampleProbe *p=(ExampleProbe *)ctx;(void)now;p->cancelled=true;p->abort(p->port);}
const MbExecutorProtocol exampleProbeProtocol={probe_start,probe_poll,probe_event,probe_cancel};
#endif
