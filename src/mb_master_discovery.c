#include "yambex_master_discovery.h"
#if defined(MB_FEATURE_MASTER_DISCOVERY)
#include <string.h>
static bool same(const MbMasterRequest *a,const MbMasterRequest *b)
{return a->function==b->function && a->address==b->address && a->quantity==b->quantity;}
static uint8_t known_address(const uint8_t *list,uint16_t index)
{uint8_t address;MB_MASTER_TABLE_READ(address,list,index);return address;}
static bool known(const MbMasterDiscovery *d,uint16_t a)
{uint16_t i;for(i=0;i<d->known_count;++i)if(known_address(d->known,i)==a)return true;return false;}
static void next_address(MbMasterDiscovery *d)
{
    uint16_t i;
    if(d->known_index<d->known_count) d->address=known_address(d->known,d->known_index++);
    else {
        while(d->cursor<=d->last && known(d,d->cursor)) ++d->cursor;
        if(d->cursor>d->last) {d->active=false;return;}
        d->address=(uint8_t)d->cursor++;
    }
    d->replied=false;d->line_error=false;
    for(i=0;i<d->profile_count;++i) {d->candidates[i].next_probe=0;d->candidates[i].possible=true;}
}
int mbMasterDiscoveryInit(MbMasterDiscovery *d,const MbDiscoveryProfile *profiles,uint16_t count,
    MbDiscoveryCandidate *candidates,const uint8_t *list,uint16_t known_count,uint8_t first,uint8_t last,
    uint64_t deadline,uint32_t cost,uint32_t gap,
    bool (*offer)(void *,uint8_t,const MbMasterRequest *),void (*found)(void *,const MbDiscoveryResult *),void *ctx)
{
    uint16_t i,j;
    if(!d || !profiles || !count || !candidates || !first || last>247u || first>last ||
       (known_count && !list) || !cost || !offer || !found) return -1;
    for(i=0;i<known_count;++i) {
        if(known_address(list,i)<first || known_address(list,i)>last) return -1;
        for(j=0;j<i;++j) if(known_address(list,i)==known_address(list,j)) return -1;
    }
    for(i=0;i<count;++i) {
        MB_MASTER_LOAD(MbDiscoveryProfile,profile,profiles+i);
        if(!profile->id || !profile->probes || !profile->probe_count || !profile->matches) return -1;
        for(j=0;j<i;++j) {MB_MASTER_LOAD(MbDiscoveryProfile,other,profiles+j);if(profile->id==other->id) return -1;}
        for(j=0;j<profile->probe_count;++j) {
            MB_MASTER_LOAD(MbMasterRequest,p,profile->probes+j);
            if(p->function<1 || p->function>4 || !mbMasterFunctionEnabled(p->function) || !p->quantity ||
               p->quantity>MB_M_READ_LIMIT(p->function) ||
               (uint32_t)p->address+p->quantity>65536u || p->data_size) return -1;
        }
    }
    memset(d,0,sizeof(*d));d->profiles=profiles;d->profile_count=count;d->candidates=candidates;
    d->known=list;d->known_count=known_count;d->first=first;d->last=last;d->cursor=first;
    d->deadline_ms=deadline;d->probe_cost_ms=cost;d->gap_ms=gap;d->offer=offer;d->found=found;d->ctx=ctx;
    d->active=true;next_address(d);return 0;
}
void mbMasterDiscoveryStep(MbMasterDiscovery *d,uint64_t now)
{
    uint16_t i,matches=0;uint32_t model=0;
    if(!d || !d->active || d->paused || d->pending) return;
    for(i=0;i<d->profile_count;++i) {
        const MbDiscoveryCandidate *c=d->candidates+i;
        MB_MASTER_LOAD(MbDiscoveryProfile,profile,d->profiles+i);
        if(c->possible && c->next_probe<profile->probe_count) {
            if(now>=d->deadline_ms || d->probe_cost_ms>d->deadline_ms-now) {d->active=false;return;}
            if(now<d->next_offer_ms) return;
            MB_MASTER_TABLE_READ(d->request,profile->probes,c->next_probe);
            if(d->offer(d->ctx,d->address,&d->request)) {
                d->pending=true;d->next_offer_ms=now+(uint64_t)d->probe_cost_ms+d->gap_ms;
                if(d->next_offer_ms<now)d->next_offer_ms=UINT64_MAX;
            }
            return;
        }
        if(c->possible) {++matches;model=profile->id;}
    }
    {MbDiscoveryResult result;result.address=d->address;result.candidates=matches;
     result.model_id=matches==1?model:0;
     result.status=d->line_error?MB_DISCOVERY_LINE_ERROR:(!d->replied?MB_DISCOVERY_NO_REPLY:
        (matches==0?MB_DISCOVERY_UNKNOWN:(matches==1?MB_DISCOVERY_UNIQUE:MB_DISCOVERY_AMBIGUOUS)));
     d->found(d->ctx,&result);}
    if(d->active) next_address(d);
}
void mbMasterDiscoveryResult(MbMasterDiscovery *d,const MbMasterResult *r,uint64_t now)
{
    uint16_t i;
    if(!d || !d->pending || !r) return;
    d->pending=false;
    if(d->abort_requested) {d->active=false;return;}
    if(r->outcome==MB_MASTER_SUCCESS || r->outcome==MB_MASTER_EXCEPTION) d->replied=true;
    if(r->outcome!=MB_MASTER_SUCCESS && r->outcome!=MB_MASTER_EXCEPTION && r->outcome!=MB_MASTER_TIMEOUT) d->line_error=true;
    for(i=0;i<d->profile_count;++i) {
        MbDiscoveryCandidate *c=d->candidates+i;MB_MASTER_LOAD(MbDiscoveryProfile,p,d->profiles+i);
        if(c->possible && c->next_probe<p->probe_count) {
            MB_MASTER_LOAD(MbMasterRequest,probe,p->probes+c->next_probe);
            if(!same(probe,&d->request)) continue;
            if(r->outcome!=MB_MASTER_SUCCESS || !r->pdu || !p->matches(p->ctx,c->next_probe,r->pdu,r->pdu_size)) c->possible=false;
            else ++c->next_probe;
        }
    }
    /* Keep the dispatch-time budget even when an answer was unusually fast. */
    if(d->next_offer_ms<now)d->next_offer_ms=now;
}
void mbMasterDiscoveryPause(MbMasterDiscovery *d,bool pause) {if(d)d->paused=pause;}
void mbMasterDiscoveryStop(MbMasterDiscovery *d)
{if(d) {d->abort_requested=true;if(!d->pending)d->active=false;}}
#endif
