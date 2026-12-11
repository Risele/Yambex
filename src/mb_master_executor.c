#include "yambex_master_executor.h"
#if defined(MB_FEATURE_MASTER_GROUPS) && defined(MB_FEATURE_EXECUTOR)
static MbExecutorStatus service(void *ctx,uint32_t now)
{
    MbMasterGroupJob *j=(MbMasterGroupJob *)ctx;MbMasterGroupRun *r=j->run;
    MbMaster *m=r->endpoint.master;
    /* Apply cancellation/deadlines before a transport can claim prepared TX. */
    if(r->active) j->status=mbMasterGroupPoll(r,now);
    if(!j->started && r->active) {
        j->status=mbMasterGroupStartNext(r,now);
        if(r->waiting) j->started=true;
    }
    if(j->service) j->service(j->transport_ctx,m,now);
    j->status=mbMasterGroupPoll(r,now);
    if(m->state!=MB_MASTER_IDLE || r->waiting || r->publishing) return MB_EXEC_WAIT;
    if(!j->started && r->active) return MB_EXEC_WAIT; /* data lock is busy */
    if(j->status==MB_GROUP_DONE || j->status==MB_GROUP_MORE) return MB_EXEC_DONE;
    if(j->status==MB_GROUP_CANCELLED) return MB_EXEC_CANCELLED;
    if(j->status==MB_GROUP_EXPIRED) return MB_EXEC_EXPIRED;
    return MB_EXEC_FAILED;
}
static MbExecutorStatus start(void *ctx,uint32_t now)
{MbMasterGroupJob *j=(MbMasterGroupJob *)ctx;j->started=false;return service(ctx,now);}
static void event(void *ctx,const void *e)
{MbMasterGroupJob *j=(MbMasterGroupJob *)ctx;if(j->event)j->event(j->transport_ctx,j->run->endpoint.master,e);}
static void cancel(void *ctx,uint32_t now)
{MbMasterGroupJob *j=(MbMasterGroupJob *)ctx;mbMasterGroupCancel(j->run,now);}
const MbExecutorProtocol mbMasterGroupProtocol={start,service,event,cancel};
#endif
