#include "yambex_master_poll.h"
#if defined(MB_FEATURE_MASTER_POLL)
#include <string.h>
static uint64_t add_time(uint64_t a,uint64_t b) {return UINT64_MAX-a<b?UINT64_MAX:a+b;}
int mbMasterPollerInit(MbMasterPoller *p,MbPollTask *tasks,uint16_t count,MbPollOffer offer,void *ctx)
{
    uint16_t i,j;
    if(!p || !tasks || !count || !offer) return -1;
    for(i=0;i<count;++i) {
        if(!tasks[i].id || !tasks[i].period_ms || tasks[i].pending ||
           (tasks[i].device && tasks[i].device->failure_limit && !tasks[i].device->probe_interval_ms)) return -1;
        for(j=0;j<i;++j) if(tasks[i].id==tasks[j].id) return -1;
    }
    memset(p,0,sizeof(*p));p->tasks=tasks;p->count=count;p->offer=offer;p->ctx=ctx;return 0;
}
uint16_t mbMasterPollerStep(MbMasterPoller *p,uint64_t now,uint16_t limit)
{
    uint16_t visited=0,offered=0,accepted=0;
    if(!p || !limit) return 0;
    while(visited<p->count && offered<limit) {
        MbPollTask *t=p->tasks+p->cursor;MbPollDevice *d=t->device;
        p->cursor=(uint16_t)((p->cursor+1u)%p->count);++visited;
        if(!t->enabled || t->pending || now<t->next_ms) continue;
        if(d && d->offline && (d->probe_pending || now<d->next_probe_ms)) continue;
        ++offered;
        if(!p->offer(p->ctx,t)) continue;
        t->pending=true;t->probe=d && d->offline;++t->starts;++accepted;
        if(t->probe) d->probe_pending=true;
        {uint64_t missed=(now-t->next_ms)/t->period_ms;
         t->skipped=add_time(t->skipped,missed);
         t->next_ms=add_time(now,t->period_ms-((now-t->next_ms)%t->period_ms));}
    }
    return accepted;
}
void mbMasterPollerComplete(MbPollTask *t,bool success,uint64_t now)
{
    MbPollDevice *d;
    if(!t || !t->pending) return;
    t->pending=false;d=t->device;
    if(!d || !d->failure_limit) return;
    if(t->probe) d->probe_pending=false;
    if(success) {d->failures=0;d->offline=false;}
    else {
        if(d->failures<UINT16_MAX) ++d->failures;
        if(d->failures>=d->failure_limit) {d->offline=true;d->next_probe_ms=add_time(now,d->probe_interval_ms);}
    }
    t->probe=false;
}
int mbMasterPollerRequest(MbPollTask *t,uint64_t now)
{if(!t || !t->enabled) return -1;if(t->pending)return 1;t->next_ms=now;return 0;}
#endif
