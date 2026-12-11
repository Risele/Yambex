#include "yambex_executor.h"
#include "yambex/mb_master_config.h"
#if defined(MB_FEATURE_EXECUTOR)
#include "yambex_executor.h"
#include <string.h>
#include <stddef.h>
static void notify(MbExecutor *e,const MbExecutorJob *j,MbExecutorStatus status)
{
    ++e->completed;
    if(status==MB_EXEC_EXPIRED) ++e->expired;
    if(j->completed) {e->notifying=true;j->completed(j->ctx,j->id,status);e->notifying=false;}
}
int mbExecutorInit(MbExecutor *e,MbExecutorQueue q)
{
    if(!e || !q.send || !q.receive) return -1;
    memset(e,0,sizeof(*e));e->queue=q;return 0;
}
bool mbExecutorSubmit(const MbExecutorQueue *q,const MbExecutorJob *j)
{
    if(!q || !q->send || !j || !j->id || !j->protocol || !j->protocol->start ||
       !j->protocol->poll || !j->protocol->cancel || j->start_timeout_us>=UINT32_C(0x80000000)) return false;
    return q->send(q->ctx,j);
}
void mbExecutorPoll(MbExecutor *e,uint32_t now)
{
    MbExecutorStatus status;
    if(!e || e->notifying) return;
    if(!e->running) {
        if(!e->queue.receive(e->queue.ctx,&e->active)) {e->draining=false;return;}
        if(e->draining || (e->active.valid && !e->active.valid(e->active.ctx))) {
            notify(e,&e->active,MB_EXEC_CANCELLED);return;
        }
        if(e->active.start_timeout_us && (uint32_t)(now-e->active.enqueued_us)>=e->active.start_timeout_us) {
            notify(e,&e->active,MB_EXEC_EXPIRED);return;
        }
        e->running=true;e->cancelling=false;++e->started;
        status=e->active.protocol->start(e->active.ctx,now);
    } else status=e->active.protocol->poll(e->active.ctx,now);
    /* A protocol reports terminal only after hardware and its memory are free. */
    if(status!=MB_EXEC_WAIT) {e->running=false;notify(e,&e->active,status);}
}
void mbExecutorEvent(MbExecutor *e,uint64_t id,const void *event)
{
    if(e && e->running && !e->notifying && e->active.id==id && e->active.protocol->event)
        e->active.protocol->event(e->active.ctx,event);
}
void mbExecutorCancelActive(MbExecutor *e,uint32_t now)
{
    if(e && e->running && !e->cancelling && !e->notifying) {
        e->cancelling=true;e->active.protocol->cancel(e->active.ctx,now);
    }
}
void mbExecutorDrain(MbExecutor *e,uint32_t now)
{if(e && !e->notifying) {e->draining=true;mbExecutorCancelActive(e,now);}}

#endif
