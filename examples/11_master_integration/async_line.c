#include "async_line.h"
#if defined(MB_FEATURE_MASTER_GROUPS) && defined(MB_FEATURE_EXECUTOR)
#include <string.h>

static uint64_t new_id(ExampleLine *line)
{ return line->next_id==UINT64_MAX ? 0 : ++line->next_id; }
static void finish(ExampleGroup *g)
{
    /* The executor has already relinquished this context and transport. */
    g->state=EXAMPLE_GROUP_IDLE;g->job.id=0;
    if(g->done) {g->notifying=true;g->done(g->done_ctx,&g->run.result);g->notifying=false;}
}
static MbExecutorStatus start(void *ctx,uint32_t now)
{ return mbMasterGroupProtocol.start(&((ExampleGroup *)ctx)->part,now); }
static MbExecutorStatus poll(void *ctx,uint32_t now)
{ return mbMasterGroupProtocol.poll(&((ExampleGroup *)ctx)->part,now); }
static void event(void *ctx,const void *value)
{ mbMasterGroupProtocol.event(&((ExampleGroup *)ctx)->part,value); }
static void cancel(void *ctx,uint32_t now)
{ mbMasterGroupProtocol.cancel(&((ExampleGroup *)ctx)->part,now); }
static const MbExecutorProtocol protocol={start,poll,event,cancel};
static bool valid(void *ctx) { return !((ExampleGroup *)ctx)->cancelled; }
static void completed(void *ctx,uint64_t id,MbExecutorStatus status)
{
    ExampleGroup *g=(ExampleGroup *)ctx;
    (void)id;
    g->job.id=0;
    if(status==MB_EXEC_DONE && g->run.active && g->part.status==MB_GROUP_MORE) {
        /* No recursive service or resending: only the NEXT part is pending. */
        g->state=EXAMPLE_GROUP_WAIT_QUEUE;
        return;
    }
    if(g->run.active) {
        /* Queue rejection before start has no protocol.cancel call. Close the
           begun group here; it never owned TX or another active line job. */
        mbMasterGroupCancel(&g->run,g->line->now_us);
        (void)mbMasterGroupPoll(&g->run,g->line->now_us);
    }
    finish(g);
}
int exampleLineInit(ExampleLine *line,MbExecutorQueue queue,ExampleGroup *groups,uint16_t count)
{
    uint16_t i;
    if(!line || !groups || !count || !queue.send || !queue.receive)return -1;
    memset(line,0,sizeof(*line));line->queue=queue;line->groups=groups;line->count=count;
    if(mbExecutorInit(&line->executor,queue))return -1;
    for(i=0;i<count;++i) {memset(groups+i,0,sizeof(*groups));groups[i].line=line;}
    return 0;
}
int exampleGroupBegin(ExampleGroup *g,const ExampleGroupLaunch *launch,uint32_t now)
{
    int status;
    if(!g || !g->line || !launch)return MB_MASTER_ARGUMENT;
    if(g->state!=EXAMPLE_GROUP_IDLE || g->notifying || g->line->stepping)return MB_MASTER_BUSY;
    status=mbMasterGroupBegin(&g->run,launch->plan,launch->device,launch->endpoint,
        launch->workspace,launch->workspace_size,launch->version,now,launch->timeout_us);
    if(status)return status; /* No final notification for an unaccepted launch. */
    memset(&g->part,0,sizeof(g->part));g->part.run=&g->run;
    g->part.transport_ctx=launch->transport_ctx;g->part.service=launch->service;g->part.event=launch->event;
    memset(&g->job,0,sizeof(g->job));g->job.protocol=&protocol;g->job.ctx=g;
    g->job.valid=valid;g->job.completed=completed;
    /* One group deadline includes initial queueing and every continuation. */
    g->job.enqueued_us=now;g->job.start_timeout_us=launch->timeout_us;
    g->done=launch->done;g->done_ctx=launch->done_ctx;
    g->cancelled=false;g->state=EXAMPLE_GROUP_WAIT_QUEUE;
    return MB_MASTER_OK;
}
void exampleGroupCancel(ExampleGroup *g)
{ if(g && g->state!=EXAMPLE_GROUP_IDLE && !g->notifying)g->cancelled=true; }
void exampleLineEvent(ExampleLine *line,uint64_t id,const void *value)
{ if(line && !line->stepping)mbExecutorEvent(&line->executor,id,value); }
void exampleLineStep(ExampleLine *line,uint32_t now)
{
    uint16_t i;
    if(!line || line->stepping)return;
    line->stepping=true;line->now_us=now;
    if(line->executor.running && line->executor.active.protocol==&protocol &&
       ((ExampleGroup *)line->executor.active.ctx)->cancelled)
        mbExecutorCancelActive(&line->executor,now);
    mbExecutorPoll(&line->executor,now);
    /* Bounded round-robin retry. No loop waiting for queue space or data lock. */
    for(i=0;i<line->count;++i) {
        ExampleGroup *g=line->groups+line->cursor;
        line->cursor=(uint16_t)((line->cursor+1u)%line->count);
        if(g->state!=EXAMPLE_GROUP_WAIT_QUEUE)continue;
        if(g->cancelled)mbMasterGroupCancel(&g->run,now);
        (void)mbMasterGroupPoll(&g->run,now);
        if(!g->run.active) {finish(g);continue;}
        if(!g->job.id)g->job.id=new_id(line);
        if(!g->job.id) {
            mbMasterGroupCancel(&g->run,now);(void)mbMasterGroupPoll(&g->run,now);
            finish(g);continue; /* Never wrap event identity. */
        }
        if(mbExecutorSubmit(&line->queue,&g->job))g->state=EXAMPLE_GROUP_QUEUED;
    }
    line->cursor=(uint16_t)((line->cursor+1u)%line->count);
    line->stepping=false;
}
bool exampleLineSubmitOther(ExampleLine *line,const MbExecutorJob *job,uint32_t now,uint64_t *id)
{
    MbExecutorJob copy;
    if(!line || !job || !id)return false;
    copy=*job;copy.id=new_id(line);copy.enqueued_us=now;
    if(!copy.id || !mbExecutorSubmit(&line->queue,&copy))return false;
    *id=copy.id;return true;
}
#endif
