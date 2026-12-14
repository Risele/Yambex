#include "async_line.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* Queue fixture only. Shipped example uses the application's native backend. */
typedef struct {MbExecutorJob items[2];unsigned head,count;} Queue;
static bool push(void *ctx,const MbExecutorJob *job)
{
    Queue *q=(Queue *)ctx;if(q->count==2)return false;
    q->items[(q->head+q->count)%2]=*job;++q->count;return true;
}
static bool pop(void *ctx,MbExecutorJob *job)
{
    Queue *q=(Queue *)ctx;if(!q->count)return false;
    *job=q->items[q->head];q->head=(q->head+1)%2;--q->count;return true;
}
static MbExecutorStatus other_start(void *ctx,uint32_t now)
{(void)now;++*(unsigned *)ctx;return MB_EXEC_DONE;}
static void other_cancel(void *ctx,uint32_t now){(void)ctx;(void)now;}
static const MbExecutorProtocol other={other_start,other_start,NULL,other_cancel};
typedef struct {
    unsigned sends,done;MbMasterToken token;uint16_t tx_size;
    MbMasterGroupResult result;
} Port;
typedef struct {unsigned kind;uint32_t when;MbMasterToken token;unsigned flags;} Event;
static void service(void *ctx,MbMaster *master,uint32_t now)
{
    Port *p=(Port *)ctx;uint16_t n;MbMasterToken token;(void)now;
    if(mbMasterGetTx(master,&n,&token) && token!=p->token) {
        p->token=token;p->tx_size=n;++p->sends;
    }
}
static void event(void *ctx,MbMaster *m,const void *value)
{
    Port *p=(Port *)ctx;const Event *e=(const Event *)value;
    uint8_t response[]={1,3,2,0,7,0,0};uint16_t crc;
    if(e->kind==0)mbMasterOnTx(m,e->token,p->tx_size,e->flags,0,e->when);
    if(e->kind==1) {
        crc=mbCalculateCrc(response,5);response[5]=(uint8_t)crc;response[6]=(uint8_t)(crc>>8);
        mbMasterOnRtuRx(m,e->token,response,7,MB_MASTER_RX_START|MB_MASTER_RX_END,e->when);
    }
    if(e->kind==2)mbMasterOnTransportReady(m,e->token);
}
static void done(void *ctx,const MbMasterGroupResult *result)
{Port *p=(Port *)ctx;++p->done;p->result=*result;}
typedef struct {
    Queue queue;ExampleLine line;ExampleGroup jobs[2];
    MbMaster master;MbMasterEndpoint endpoint;MbMasterDevice device;
    uint8_t tx[256],rx[256],work[4];uint16_t values[2];
    MbMasterField fields[2];MbMasterGroup group;MbMasterGroupPlan plan;MbMasterGroupPart parts[2];
    ExampleGroupLaunch launch;Port port;unsigned others;
} Fixture;
static void setup(Fixture *f)
{
    MbExecutorQueue q;MbMasterField fields[]={MREG(0,MB_TYPE_UINT16,&f->values[0]),MREG(2,MB_TYPE_UINT16,&f->values[1])};
    memset(f,0,sizeof(*f));memcpy(f->fields,fields,sizeof(fields));
    q.ctx=&f->queue;q.send=push;q.receive=pop;
    assert(exampleLineInit(&f->line,q,f->jobs,2)==0);
    assert(mbMasterInit(&f->master,f->tx,256,f->rx,256)==0);
    f->endpoint.master=&f->master;f->endpoint.unit=1;f->endpoint.response_timeout_us=30;f->endpoint.total_timeout_us=80;
    f->group.fields=f->fields;f->group.field_count=2;f->group.function=3;f->group.publication=MB_GROUP_PUBLISH_COMPLETE;
    assert(mbMasterGroupPrepare(&f->plan,&f->group,f->parts,2)==0 && f->plan.count==2);
    f->launch.plan=&f->plan;f->launch.device=&f->device;f->launch.endpoint=&f->endpoint;
    f->launch.workspace=f->work;f->launch.workspace_size=4;f->launch.timeout_us=100;
    f->launch.transport_ctx=&f->port;f->launch.service=service;f->launch.event=event;
    f->launch.done=done;f->launch.done_ctx=&f->port;
}
static void submit_other(Fixture *f,uint32_t now)
{
    MbExecutorJob job={0};uint64_t id;
    job.protocol=&other;job.ctx=&f->others;
    assert(exampleLineSubmitOther(&f->line,&job,now,&id) && id);
}
static void deliver(Fixture *f,unsigned kind,uint32_t when,unsigned flags)
{
    Event e={kind,when,f->port.token,flags};
    exampleLineEvent(&f->line,f->line.executor.active.id,&e);
}
static void answer(Fixture *f,uint32_t when)
{deliver(f,0,when,MB_MASTER_TX_SENT|MB_MASTER_TX_RELEASED);deliver(f,1,when+1,0);}
static void full_continuation(void)
{
    Fixture f;uint64_t first_id;Event old;
    setup(&f);assert(exampleGroupBegin(&f.jobs[0],&f.launch,0)==0);
    exampleLineStep(&f.line,0);exampleLineStep(&f.line,1);assert(f.port.sends==1);
    first_id=f.line.executor.active.id;
    submit_other(&f,1);submit_other(&f,1);answer(&f,2);exampleLineStep(&f.line,4);
    assert(f.jobs[0].state==EXAMPLE_GROUP_WAIT_QUEUE && f.jobs[0].run.part==1);
    assert(f.port.sends==1 && f.port.done==0 && f.values[0]==0);
    exampleLineStep(&f.line,5); /* first other job; continuation enters tail */
    assert(f.others==1 && f.jobs[0].state==EXAMPLE_GROUP_QUEUED);
    exampleLineStep(&f.line,6);assert(f.others==2 && f.port.sends==1);
    exampleLineStep(&f.line,7);assert(f.port.sends==2 && f.line.executor.active.id!=first_id);
    old.kind=0;old.when=8;old.token=f.port.token;old.flags=MB_MASTER_TX_ERROR|MB_MASTER_TX_RELEASED;
    exampleLineEvent(&f.line,first_id,&old);assert(!f.master.pending);
    answer(&f,8);exampleLineStep(&f.line,10);
    assert(f.port.done==1 && f.port.result.status==MB_GROUP_DONE && f.port.result.completed==2);
    assert(f.values[0]==7 && f.values[1]==7 && f.jobs[0].state==EXAMPLE_GROUP_IDLE);
    exampleLineStep(&f.line,11);exampleGroupCancel(&f.jobs[0]);assert(f.port.done==1);
}
static void queued_end(unsigned mode)
{
    Fixture f;setup(&f);
    if(mode==2)f.launch.timeout_us=2;
    assert(exampleGroupBegin(&f.jobs[0],&f.launch,0)==0);
    if(mode==0)exampleGroupCancel(&f.jobs[0]); /* before queue acceptance */
    exampleLineStep(&f.line,0);
    if(mode==1)exampleGroupCancel(&f.jobs[0]); /* accepted, not started */
    exampleLineStep(&f.line,mode==2?3:1);
    assert(f.port.sends==0 && f.port.done==1 && !f.jobs[0].run.active);
    assert(f.port.result.status==(mode==2?MB_GROUP_EXPIRED:MB_GROUP_CANCELLED));
    exampleLineStep(&f.line,4);assert(f.port.done==1);
}
static void active_cancel(void)
{
    Fixture f;setup(&f);assert(exampleGroupBegin(&f.jobs[0],&f.launch,0)==0);
    exampleLineStep(&f.line,0);exampleLineStep(&f.line,1);
    submit_other(&f,1);exampleGroupCancel(&f.jobs[0]);exampleLineStep(&f.line,2);
    assert(f.port.done==0 && f.line.executor.running && f.master.leased);
    deliver(&f,0,3,MB_MASTER_TX_RELEASED);exampleLineStep(&f.line,3);
    assert(f.port.done==0 && f.others==0 && f.master.state==MB_MASTER_RECOVERING);
    deliver(&f,2,4,0);exampleLineStep(&f.line,4);
    assert(f.port.done==1 && f.port.result.status==MB_GROUP_CANCELLED && f.others==0);
    exampleLineStep(&f.line,5);assert(f.others==1 && f.port.done==1);
}
static void stopped_continuation(bool expire)
{
    Fixture f;setup(&f);if(expire)f.launch.timeout_us=5;
    assert(exampleGroupBegin(&f.jobs[0],&f.launch,0)==0);
    exampleLineStep(&f.line,0);exampleLineStep(&f.line,1);
    submit_other(&f,1);submit_other(&f,1);answer(&f,2);exampleLineStep(&f.line,4);
    if(!expire)exampleGroupCancel(&f.jobs[0]);
    exampleLineStep(&f.line,6);
    assert(f.port.sends==1 && f.port.done==1 && f.port.result.completed==1);
    assert(f.port.result.status==(expire?MB_GROUP_EXPIRED:MB_GROUP_CANCELLED) && f.values[0]==0);
}
int main(void)
{
    full_continuation();queued_end(0);queued_end(1);queued_end(2);
    active_cancel();stopped_continuation(false);stopped_continuation(true);
    puts("PASS async example: full continuation FIFO, stale ID, cancellation before queue/start, deadline, TX lease and recovery");
    return 0;
}
