#include "yambex_executor.h"
#include "yambex_master_discovery.h"
#include "yambex_master_executor.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Test double for an EXTERNAL queue, never shipped as an executor backend. */
typedef struct {MbExecutorJob jobs[4];unsigned head,count;} Queue;
static bool send_job(void *p,const MbExecutorJob *j) {Queue *q=(Queue *)p;if(q->count==4)return false;q->jobs[(q->head+q->count++)%4]=*j;return true;}
static bool receive_job(void *p,MbExecutorJob *j) {Queue *q=(Queue *)p;if(!q->count)return false;*j=q->jobs[q->head++%4];--q->count;return true;}
typedef struct {unsigned started,events,done;bool cancelled,ready;MbExecutorStatus result;} Operation;
static MbExecutorStatus start(void *p,uint32_t now) {Operation *o=(Operation *)p;(void)now;++o->started;return MB_EXEC_WAIT;}
static MbExecutorStatus poll(void *p,uint32_t now) {Operation *o=(Operation *)p;(void)now;return !o->ready?MB_EXEC_WAIT:(o->cancelled?MB_EXEC_CANCELLED:MB_EXEC_DONE);}
static void event(void *p,const void *e) {Operation *o=(Operation *)p;(void)e;++o->events;}
static void cancel(void *p,uint32_t now) {Operation *o=(Operation *)p;(void)now;o->cancelled=true;}
static void completed(void *p,uint64_t id,MbExecutorStatus s) {Operation *o=(Operation *)p;(void)id;++o->done;o->result=s;}
static const MbExecutorProtocol protocol={start,poll,event,cancel};
static void transport(void *ctx,MbMaster *m,uint32_t now)
{
    uint16_t n;MbMasterToken token;const uint8_t *p=mbMasterGetTx(m,&n,&token);(void)ctx;
    if(!p)return;
    mbMasterOnTx(m,token,n,MB_MASTER_TX_SENT|MB_MASTER_TX_RELEASED,0,now);
    /* FC06 response equals request; RX owns its own storage. */
    assert(p[1]==6);assert(mbMasterOnRtuRx(m,token,p,n,3,now+1)==1);
}
static void group_fifo(void)
{
    uint16_t a=1,b=2;MbMasterField fields[]={MREG(0,MB_TYPE_UINT16,&a),MREG(10,MB_TYPE_UINT16,&b)};
    MbMasterGroup g={fields,2,6,0,MB_GROUP_PUBLISH_RESPONSE};MbMasterGroupPlan plan;MbMasterGroupPart parts[2];
    MbMaster m;uint8_t tx[256],rx[256];MbMasterDevice device;MbMasterEndpoint ep;MbMasterGroupRun run;
    MbMasterGroupJob gj;MbExecutorJob job;Queue q;MbExecutor e;MbExecutorQueue backend;Operation other;
    memset(&device,0,sizeof(device));memset(&ep,0,sizeof(ep));memset(&run,0,sizeof(run));memset(&gj,0,sizeof(gj));
    memset(&job,0,sizeof(job));memset(&q,0,sizeof(q));memset(&other,0,sizeof(other));other.ready=true;
    assert(mbMasterInit(&m,tx,256,rx,256)==0);ep.master=&m;ep.unit=1;ep.total_timeout_us=100;ep.response_timeout_us=30;
    assert(mbMasterGroupPrepare(&plan,&g,parts,2)==0);
    assert(mbMasterGroupBegin(&run,&plan,&device,&ep,NULL,0,0,0,1000)==0);
    gj.run=&run;gj.service=transport;backend.ctx=&q;backend.send=send_job;backend.receive=receive_job;
    assert(mbExecutorInit(&e,backend)==0);job.id=1;job.ctx=&gj;job.protocol=&mbMasterGroupProtocol;
    assert(mbExecutorSubmit(&backend,&job));job.id=2;job.ctx=&other;job.protocol=&protocol;
    assert(mbExecutorSubmit(&backend,&job));mbExecutorPoll(&e,0);
    assert(!e.running && run.result.completed==1 && run.active);
    job.id=3;job.ctx=&gj;job.protocol=&mbMasterGroupProtocol;assert(mbExecutorSubmit(&backend,&job));
    mbExecutorPoll(&e,2);assert(other.started==1 && run.result.completed==1);mbExecutorPoll(&e,3);
    b=33;mbExecutorPoll(&e,4);assert(run.result.status==MB_GROUP_DONE && tx[5]==33);
}
/* Complete FC06 using an independent TCP receive buffer. */
static void echo_tcp_write(void *ctx, MbMaster *master, uint32_t now)
{
    uint8_t *reply = (uint8_t *)ctx;
    MbMasterToken token;
    uint16_t length;
    const uint8_t *request = mbMasterGetTx(master, &length, &token);
    if (!request) return;
    assert(length == 12 && request[7] == 6);
    memcpy(reply, request, length);
    mbMasterOnTx(master, token, length, MB_MASTER_TX_SENT | MB_MASTER_TX_RELEASED, 0, now);
    assert(mbMasterOnTcpFrame(master, token, master->tid_generation, reply, length, now) == 1);
}

static void record_group(void *context, const MbMasterGroupResult *result)
{
    *(MbMasterGroupResult *)context = *result;
}

static void group_reconnect(void)
{
    uint16_t value = 7;
    MbMasterField fields[] = {MREG(0,MB_TYPE_UINT16,&value), MREG(10,MB_TYPE_UINT16,&value)};
    MbMasterGroup group = {fields,2,6,0,MB_GROUP_PUBLISH_RESPONSE};
    MbMasterGroupPlan plan;
    MbMasterGroupPart parts[2];
    MbMasterGroupResult reported;
    MbMaster master;
    MbMasterEndpoint ep;
    MbMasterDevice device;
    MbMasterGroupRun run;
    MbMasterGroupJob job;
    uint8_t tx[20], rx[20], reply[20], data[] = {0,7};
    MbMasterRequest request = {6,0,1,data,2};
    MbMasterResult result;
    uint32_t i;

    memset(&device, 0, sizeof(device));
    memset(&run, 0, sizeof(run));
    memset(&job, 0, sizeof(job));
    memset(&ep, 0, sizeof(ep));
    assert(mbMasterInit(&master, tx, sizeof(tx), rx, sizeof(rx)) == 0);
    ep.master = &master;
    ep.unit = 1;
    ep.mode = MB_MODE_TCP;
    ep.generation = 1;
    ep.response_timeout_us = 20;
    ep.total_timeout_us = 100;
    for (i = 0; i < 65535u; ++i) {
        assert(mbMasterStart(&master, &ep, &request, 0) == MB_MASTER_OK);
        assert(master.transaction_id == i);
        echo_tcp_write(reply, &master, 1);
        assert(mbMasterTakeResult(&master, &result) && result.outcome == MB_MASTER_SUCCESS);
        mbMasterReleaseResult(&master);
    }
    assert(mbMasterGroupPrepare(&plan, &group, parts, 2) == 0);
    run.completed = record_group;
    run.notify_ctx = &reported;
    job.run = &run;
    job.service = echo_tcp_write;
    job.transport_ctx = reply;
    assert(mbMasterGroupBegin(&run, &plan, &device, &ep, NULL, 0, 0, 0, 1000) == 0);
    assert(mbMasterGroupProtocol.start(&job, 1) == MB_EXEC_DONE);
    assert(master.transaction_id == 65535u && run.result.completed == 1);
    assert(mbMasterGroupProtocol.start(&job, 2) == MB_EXEC_FAILED);
    assert(reported.status == MB_GROUP_INVALID && reported.start_status == MB_MASTER_RECONNECT);
    assert(reported.failed_part == 1 && reported.completed == 1 && reported.unsent == 1);
    assert(master.state == MB_MASTER_IDLE);
    ++ep.generation;
    assert(mbMasterGroupBegin(&run, &plan, &device, &ep, NULL, 0, 0, 0, 1000) == 0);
    assert(mbMasterGroupProtocol.start(&job, 3) == MB_EXEC_DONE && master.transaction_id == 0);
    assert(mbMasterGroupProtocol.start(&job, 4) == MB_EXEC_DONE);
    assert(reported.status == MB_GROUP_DONE && reported.start_status == MB_MASTER_OK);
    ep.generation = 0;
    assert(mbMasterGroupBegin(&run, &plan, &device, &ep, NULL, 0, 0, 0, 1000) == 0);
    assert(mbMasterGroupProtocol.start(&job, 5) == MB_EXEC_FAILED);
    assert(reported.start_status == MB_MASTER_ARGUMENT && reported.unsent == 2);
}

static void executor(void)
{
    Queue q;MbExecutor e;MbExecutorQueue backend;Operation a,b;MbExecutorJob j;
    memset(&q,0,sizeof(q));memset(&a,0,sizeof(a));memset(&b,0,sizeof(b));memset(&j,0,sizeof(j));
    backend.ctx=&q;backend.send=send_job;backend.receive=receive_job;assert(mbExecutorInit(&e,backend)==0);
    j.id=1;j.protocol=&protocol;j.ctx=&a;j.completed=completed;assert(mbExecutorSubmit(&backend,&j));
    j.id=2;j.ctx=&b;assert(mbExecutorSubmit(&backend,&j));mbExecutorPoll(&e,0);assert(a.started==1 && b.started==0);
    mbExecutorEvent(&e,2,NULL);assert(a.events==0);mbExecutorEvent(&e,1,NULL);assert(a.events==1);
    mbExecutorCancelActive(&e,1);mbExecutorPoll(&e,2);assert(a.done==0);a.ready=true;
    mbExecutorPoll(&e,3);assert(a.done==1 && a.result==MB_EXEC_CANCELLED);mbExecutorPoll(&e,4);assert(b.started==1);
    b.ready=true;mbExecutorPoll(&e,5);assert(b.done==1);mbExecutorPoll(&e,6);assert(b.done==1);
    j.start_timeout_us=2;j.enqueued_us=0;assert(mbExecutorSubmit(&backend,&j));mbExecutorPoll(&e,7);
    assert(b.result==MB_EXEC_EXPIRED);j.start_timeout_us=0;
    {unsigned i;for(i=0;i<4;++i)assert(mbExecutorSubmit(&backend,&j));assert(!mbExecutorSubmit(&backend,&j));}
    mbExecutorDrain(&e,8);{unsigned i;for(i=0;i<5;++i)mbExecutorPoll(&e,9);}
    assert(!e.draining && q.count==0 && b.done==6);
}
static unsigned offers;
static bool allow;
static bool offer(void *ctx,MbPollTask *t) {(void)ctx;(void)t;++offers;return allow;}
static void polling(void)
{
    MbPollTask tasks[2];MbPollDevice d;MbMasterPoller p;
    memset(tasks,0,sizeof(tasks));memset(&d,0,sizeof(d));d.failure_limit=1;d.probe_interval_ms=100;
    tasks[0].id=1;tasks[1].id=2;tasks[0].period_ms=10;tasks[1].period_ms=20;
    tasks[0].enabled=true;tasks[1].enabled=true;tasks[0].device=&d;tasks[1].device=&d;
    assert(mbMasterPollerInit(&p,tasks,2,offer,NULL)==0);allow=true;offers=0;
    assert(mbMasterPollerStep(&p,35,1)==1);assert(tasks[0].next_ms==40 && tasks[0].skipped==3);
    assert(mbMasterPollerRequest(tasks,36)==1);mbMasterPollerComplete(tasks,false,36);assert(d.offline);
    assert(mbMasterPollerStep(&p,100,2)==0);
    assert(mbMasterPollerStep(&p,136,2)==1);assert(d.probe_pending);assert(mbMasterPollerStep(&p,137,2)==0);
    {unsigned i;for(i=0;i<2;++i)if(tasks[i].pending)mbMasterPollerComplete(tasks+i,true,138);}
    assert(!d.offline && !d.probe_pending);allow=false;assert(mbMasterPollerStep(&p,200,1)==0);
}
static unsigned probes,finds;static uint8_t address;static MbDiscoveryResult found;
static bool discovery_offer(void *ctx,uint8_t a,const MbMasterRequest *r) {(void)ctx;assert(r->function==3);address=a;++probes;return true;}
static void discovery_found(void *ctx,const MbDiscoveryResult *r) {(void)ctx;found=*r;++finds;}
static bool match(void *ctx,uint16_t index,const uint8_t *p,uint16_t n) {(void)index;return n==4 && p[3]==*(uint8_t *)ctx;}
static void discovery(void)
{
    MbMasterRequest request={3,999,1,NULL,0};uint8_t a=7,b=8,list[]={2},pdu[]={3,2,0,7};
    MbDiscoveryProfile profiles[]={{1,&request,1,match,&a},{2,&request,1,match,&b}};
    MbDiscoveryCandidate candidates[2];MbMasterDiscovery d;MbMasterResult r;
    memset(&r,0,sizeof(r));r.outcome=MB_MASTER_SUCCESS;r.pdu=pdu;r.pdu_size=4;probes=finds=0;
    assert(mbMasterDiscoveryInit(&d,profiles,2,candidates,list,1,1,2,1000,10,10,discovery_offer,discovery_found,NULL)==0);
    mbMasterDiscoveryStep(&d,0);assert(probes==1 && address==2);
    mbMasterDiscoveryResult(&d,&r,1);mbMasterDiscoveryStep(&d,1);assert(finds==1 && found.status==MB_DISCOVERY_UNIQUE && found.model_id==1);
    mbMasterDiscoveryPause(&d,true);mbMasterDiscoveryStep(&d,2);assert(probes==1);mbMasterDiscoveryPause(&d,false);
    mbMasterDiscoveryStep(&d,19);assert(probes==1);
    mbMasterDiscoveryStep(&d,21);assert(probes==2 && address==1);r.outcome=MB_MASTER_EXCEPTION;
    mbMasterDiscoveryResult(&d,&r,22);mbMasterDiscoveryStep(&d,41);assert(found.status==MB_DISCOVERY_UNKNOWN && !d.active);
    assert(mbMasterDiscoveryInit(&d,profiles,1,candidates,NULL,0,1,1,20,10,1000,discovery_offer,discovery_found,NULL)==0);
    r.outcome=MB_MASTER_SUCCESS;mbMasterDiscoveryStep(&d,0);mbMasterDiscoveryResult(&d,&r,1);mbMasterDiscoveryStep(&d,1);
    assert(!d.active && found.status==MB_DISCOVERY_UNIQUE && finds==3);
    b=7;assert(mbMasterDiscoveryInit(&d,profiles,2,candidates,NULL,0,1,1,1000,10,0,discovery_offer,discovery_found,NULL)==0);
    r.outcome=MB_MASTER_SUCCESS;mbMasterDiscoveryStep(&d,0);mbMasterDiscoveryResult(&d,&r,1);mbMasterDiscoveryStep(&d,10);
    assert(found.status==MB_DISCOVERY_AMBIGUOUS && found.candidates==2);
}
int main(void){executor();group_fifo();group_reconnect();polling();discovery();puts("PASS executor, reconnect, scheduling and discovery");return 0;}
