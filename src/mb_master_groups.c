#include "yambex_master_groups.h"
#if MB_M_FIELDS
#include <string.h>
#include "yambex/mb_master_fields_impl.h"
#include "yambex/mb_master_fields_run.h"
#endif
#if defined(MB_FEATURE_MASTER_GROUPS)

/* Runtime plans are RAM even on AVR. Only explicit static-plan execution
 * reads the plan and parts through the independent master Flash accessor. */
#if defined(MB_FEATURE_MASTER_STATIC_PLANS)
static void load_plan(MbMasterGroupPlan *out,const MbMasterGroupPlan *source,bool flash)
{ if(flash) {MB_MASTER_TABLE_READ(*out,source,0);} else *out=*source; }
static void load_part(MbMasterGroupPart *out,const MbMasterGroupPart *source,bool flash)
{ if(flash) {MB_MASTER_TABLE_READ(*out,source,0);} else *out=*source; }
#define MB_M_PLAN(r,n) MbMasterGroupPlan n##_storage; const MbMasterGroupPlan *n=&n##_storage; load_plan(&n##_storage,(r)->plan,(r)->static_plan)
#define MB_M_PART(r,plan,index,n) MbMasterGroupPart n##_storage; const MbMasterGroupPart *n=&n##_storage; load_part(&n##_storage,(plan)->parts+(index),(r)->static_plan)
#else
#define MB_M_PLAN(r,n) const MbMasterGroupPlan *n=(r)->plan
#define MB_M_PART(r,plan,index,n) const MbMasterGroupPart *n=(plan)->parts+(index)
#endif
#if !defined(MB_MASTER_DISABLE_PLAN_BUILDER)
static uint8_t part_fc(const MbMasterGroup *g,uint16_t quantity)
{
    (void)quantity;
#if MB_M_FC05
    if(g->function==5u && quantity>1u) return 15;
#endif
#if MB_M_FC06
    if(g->function==6u && quantity>1u) return 16;
#endif
    return g->function;
}
static uint16_t group_limit(const MbMasterGroup *g)
{
    (void)g;
#if MB_M_BITS
    if(is_bit(g->function)) {
#if MB_M_READ_BITS && MB_M_WRITE_BITS
        return (uint16_t)(is_write(g->function)?1968u:2000u);
#elif MB_M_WRITE_BITS
        return 1968u;
#else
        return 2000u;
#endif
    }
#endif
#if MB_M_REGS
#if MB_M_READ_REGS && MB_M_WRITE_REGS
    return (uint16_t)(is_write(g->function)?123u:125u);
#elif MB_M_WRITE_REGS
    return 123u;
#else
    return 125u;
#endif
#endif
}
#endif
const MbMasterGroup *mbMasterProfileGroup(const MbMasterProfile *profile,uint16_t index)
{
    if(!profile) return NULL;
    MB_MASTER_LOAD(MbMasterProfile,p,profile);
    return p->groups && index<p->group_count ? p->groups+index : NULL;
}
#if !defined(MB_MASTER_DISABLE_PLAN_BUILDER)
int mbMasterGroupPrepare(MbMasterGroupPlan *plan,const MbMasterGroup *source,MbMasterGroupPart *parts,uint16_t capacity)
{
    if(!source) return MB_MASTER_ARGUMENT;
    MB_MASTER_LOAD(MbMasterGroup,g,source);
    uint16_t i,count=0,limit;uint32_t last=0;size_t total=0,max_part=0;
    MbMasterGroupPart *part=NULL;
    if(!plan || !g->fields || !g->field_count || g->field_count>256u || !parts || !capacity ||
       (g->publication!=MB_GROUP_PUBLISH_RESPONSE && g->publication!=MB_GROUP_PUBLISH_COMPLETE)) return MB_MASTER_ARGUMENT;
    if(!mbMasterFunctionEnabled(g->function)) return MB_MASTER_UNSUPPORTED;
    limit=group_limit(g);
    if(g->max_quantity && g->max_quantity<limit) limit=g->max_quantity;
    for(i=0;i<g->field_count;++i) {
        MB_MASTER_LOAD(MbMasterField,f,g->fields+i);size_t size=native_size(g->function,f);
        int valid=field_valid(g->function,f,limit);
        if(valid) return valid;
        if(i && f->address<last) return MB_MASTER_ARGUMENT;
        if(!part || f->address!=last || (f->flags&MB_FIELD_BREAK) || (uint32_t)part->quantity+f->words>limit) {
            if(count==capacity) return MB_MASTER_CAPACITY;
            part=parts+count++; memset(part,0,sizeof(*part));part->first=i;part->address=f->address;part->stage_base=total;
        }
        if(size>SIZE_MAX-total) return MB_MASTER_CAPACITY;
        ++part->count;part->quantity=(uint16_t)(part->quantity+f->words);part->stage_size+=size;
        part->function=part_fc(g,part->quantity);
        if(!mbMasterFunctionEnabled(part->function)) return MB_MASTER_UNSUPPORTED;
        total+=size;if(part->stage_size>max_part) max_part=part->stage_size;
        last=(uint32_t)f->address+f->words;
    }
    plan->group=source;plan->parts=parts;plan->count=count;
    plan->workspace_size=is_write(g->function)?0:(g->publication==MB_GROUP_PUBLISH_COMPLETE?total:max_part);
    return MB_MASTER_OK;
}
#endif
static MbMasterGroupStatus finish_group(MbMasterGroupRun *r,MbMasterGroupStatus status)
{
    MB_M_PLAN(r,plan);
    /* Discard software publication work. The master still owns any transport
       lease/recovery; the executor must wait for that independently. */
    r->active=false;r->publishing=false;r->result.status=status;r->result.failed_part=r->part;
    r->result.unsent=(uint16_t)(plan->count-r->result.completed);
    if(r->result.operation.possibly_executed && r->result.operation.outcome!=MB_MASTER_SUCCESS &&
       r->result.operation.outcome!=MB_MASTER_UNCONFIRMED && r->result.unsent) --r->result.unsent;
    if(r->completed) {r->notifying=true;r->completed(r->notify_ctx,&r->result);r->notifying=false;}
    return status;
}
static size_t data_bytes(const MbMasterGroup *g,uint16_t quantity)
{
    (void)g;(void)quantity;
#if MB_M_BITS
    if(is_bit(g->function)) {
#if MB_M_READ_BITS || MB_M_FC15
        return (quantity+7u)/8u;
#else
        return 2u; /* FC05 carries one literal 16-bit value, not packed bits. */
#endif
    }
#endif
#if MB_M_REGS
    return (size_t)quantity*2u;
#endif
}
static int begin_group(MbMasterGroupRun *r,const MbMasterGroupPlan *source,MbMasterDevice *d,
    const MbMasterEndpoint *ep,void *workspace,size_t capacity,uint32_t version,uint32_t now,uint32_t timeout
#if defined(MB_FEATURE_MASTER_STATIC_PLANS)
    ,bool flash
#endif
    )
{
    uint16_t i;
    if(!r || r->active || r->notifying) return MB_MASTER_BUSY;
    if(!source) return MB_MASTER_ARGUMENT;
#if defined(MB_FEATURE_MASTER_STATIC_PLANS)
    MbMasterGroupPlan storage;const MbMasterGroupPlan *plan=&storage;
    load_plan(&storage,source,flash);
#else
    const MbMasterGroupPlan *plan=source;
#endif
    if(!plan->parts || !plan->group || !plan->count || !d || !ep || !ep->master || !timeout || timeout>=UINT32_C(0x80000000) ||
       capacity<plan->workspace_size || (plan->workspace_size && !workspace)) return MB_MASTER_ARGUMENT;
    r->device=d;
    if(!access_valid(MB_M_ACCESS(r))) return MB_MASTER_ARGUMENT;
    MB_MASTER_LOAD(MbMasterGroup,g,plan->group);
    for(i=0;i<g->field_count;++i) {
        MB_MASTER_LOAD(MbMasterField,f,g->fields+i);
        if(!field_fits(d,g->function,f)) return MB_MASTER_CAPACITY;
    }
    for(i=0;i<plan->count;++i) {
#if defined(MB_FEATURE_MASTER_STATIC_PLANS)
        MbMasterGroupPart storage_part;const MbMasterGroupPart *p=&storage_part;
        load_part(&storage_part,plan->parts+i,flash);
#else
        const MbMasterGroupPart *p=plan->parts+i;
#endif
        size_t bytes=data_bytes(g,p->quantity);
        size_t request=5u,response=5u;
        (void)bytes;
#if MB_M_WRITE
        if(is_write(g->function)) request=MB_M_WRITE_PDU_SIZE(p->function,bytes);
#endif
#if MB_M_READ
        if(!is_write(g->function)) response=2u+bytes;
#endif
        if(request+MB_M_PDU_OFFSET(ep->mode)+MB_M_TRAILER_SIZE(ep->mode)>ep->master->tx_capacity) return MB_MASTER_CAPACITY;
#if defined(MB_FEATURE_MASTER_RTU)
        if(ep->mode==MB_MODE_RTU && ep->unit && response+3u>ep->master->rx_capacity) return MB_MASTER_CAPACITY;
#else
        (void)response;
#endif
    }
#if defined(MB_FEATURE_MASTER_STATIC_PLANS)
    r->static_plan=flash;
#endif
    r->plan=source;r->device=d;r->endpoint=*ep;r->workspace=(uint8_t *)workspace;
    r->version=version;r->started_us=now;r->timeout_us=timeout;r->part=0;r->active=true;
    r->waiting=false;r->publishing=false;r->cancelled=false;
    memset(&r->result,0,sizeof(r->result));r->result.status=MB_GROUP_RUNNING;r->result.path=ep->path;r->result.version=version;
    return MB_MASTER_OK;
}
int mbMasterGroupBegin(MbMasterGroupRun *r,const MbMasterGroupPlan *p,MbMasterDevice *d,
    const MbMasterEndpoint *e,void *w,size_t n,uint32_t v,uint32_t now,uint32_t timeout)
{
    return begin_group(r,p,d,e,w,n,v,now,timeout
#if defined(MB_FEATURE_MASTER_STATIC_PLANS)
        ,false
#endif
    );
}
#if defined(MB_FEATURE_MASTER_STATIC_PLANS)
int mbMasterGroupBeginStatic(MbMasterGroupRun *r,const MbMasterGroupPlan *p,MbMasterDevice *d,
    const MbMasterEndpoint *e,void *w,size_t n,uint32_t v,uint32_t now,uint32_t timeout)
{ return begin_group(r,p,d,e,w,n,v,now,timeout,true); }
#endif
#if MB_M_WRITE
static int build_write(MbMasterGroupRun *r)
{
    MB_M_PLAN(r,plan);
    MB_MASTER_LOAD(MbMasterGroup,g,plan->group); MB_M_PART(r,plan,r->part,p);
    uint8_t *adu=r->endpoint.master->tx;
    uint8_t *pdu=adu+MB_M_PDU_OFFSET(r->endpoint.mode);
    uint8_t *data=pdu+MB_M_WRITE_DATA_OFFSET(p->function);uint16_t i;
    size_t bytes=data_bytes(g,p->quantity);
    memset(data,0,MB_M_WRITE_PDU_SIZE(p->function,bytes)-MB_M_WRITE_DATA_OFFSET(p->function));
    (void)bytes;
    for(i=p->first;i<p->first+p->count;++i) {
        MB_MASTER_LOAD(MbMasterField,f,g->fields+i);MbValue value;size_t size=native_size(g->function,f);
#if MB_M_FC15 || MB_M_WRITE_REGS
        uint16_t rel=(uint16_t)(f->address-p->address);
#endif
        memset(&value,0,sizeof(value));
#if MB_M_WRITE_REGS
        if(f->flags&MB_FIELD_BYTES) {memcpy(data+2u*rel,field_ptr(r->device,f),size);continue;}
#endif
        if(f->flags&MB_FIELD_HANDLER) {if(f->get(r->device->ctx,f,&value)) return -1;}
        else memcpy(value.bytes,field_ptr(r->device,f),size);
#if MB_M_WRITE_REGS
        if(!is_bit(g->function) && mb_m_activate(f->type,&value,f->words)) return -1;
#endif
        if(f->check && f->check(r->device->ctx,f,&value)) return -1;
#if MB_M_WRITE_BITS
        if(is_bit(g->function)) {
            if(value.bytes[0]>1u) return -1;
#if MB_M_FC05
            if(p->function==5u) data[0]=value.bytes[0]?0xffu:0u;
#if MB_M_FC15
            else
#endif
#endif
#if MB_M_FC15
            if(value.bytes[0]) data[rel/8u]|=(uint8_t)(1u<<(rel%8u));
#endif
        }
#if MB_M_WRITE_REGS
        else
#endif
#endif
#if MB_M_WRITE_REGS
        {
            if(mb_m_to(f->type,value.bytes,f->words)) return -1;
            memcpy(data+2u*rel,value.bytes,(size_t)f->words*2u);
        }
#endif
    }
    pdu[0]=p->function;pdu[1]=(uint8_t)(p->address>>8);pdu[2]=(uint8_t)p->address;
#if MB_M_MULTI_WRITE
    if(p->function>=15u) {pdu[3]=(uint8_t)(p->quantity>>8);pdu[4]=(uint8_t)p->quantity;pdu[5]=(uint8_t)bytes;}
#endif
    return (int)MB_M_WRITE_PDU_SIZE(p->function,bytes);
}
#endif
MbMasterGroupStatus mbMasterGroupStartNext(MbMasterGroupRun *r,uint32_t now)
{
#if MB_M_READ
    MbMasterRequest request;
#endif
    int status;
    if(!r || !r->active) return r?r->result.status:MB_GROUP_INVALID;
#if MB_M_READ
    MB_M_PLAN(r,plan);
#endif
    if(r->waiting || r->publishing || r->notifying) return MB_GROUP_RUNNING;
    if(r->cancelled) return finish_group(r,MB_GROUP_CANCELLED);
    if((uint32_t)(now-r->started_us)>=r->timeout_us) return finish_group(r,MB_GROUP_EXPIRED);
    if(r->endpoint.master->state!=MB_MASTER_IDLE) return MB_GROUP_MORE;
#if MB_M_WRITE
#if MB_M_READ
    MB_MASTER_LOAD(MbMasterGroup,g,plan->group);
#endif
    if(is_write(g->function)) {
        int length;
        r->notifying=true;
        if(!lock_data(MB_M_ACCESS(r))) {r->notifying=false;return MB_GROUP_MORE;}
        if(!version_ok(r->version,MB_M_ACCESS(r))) {unlock_data(MB_M_ACCESS(r));r->notifying=false;return finish_group(r,MB_GROUP_STALE);}
        length=build_write(r);
        unlock_data(MB_M_ACCESS(r));r->notifying=false;
        if(length<0) return finish_group(r,MB_GROUP_DECODE_ERROR);
        status=mbMasterStartPdu(r->endpoint.master,&r->endpoint,
            r->endpoint.master->tx+MB_M_PDU_OFFSET(r->endpoint.mode),(uint16_t)length,now);
    }
#if MB_M_READ
    else
#endif
#endif
#if MB_M_READ
    {
        MB_M_PART(r,plan,r->part,p);
        memset(&request,0,sizeof(request));request.function=p->function;
        request.address=p->address;request.quantity=p->quantity;
        status=mbMasterStart(r->endpoint.master,&r->endpoint,&request,now);
    }
#endif
    if (status != MB_MASTER_OK) {
        r->result.start_status = (MbMasterStartStatus)status;
        return finish_group(r,MB_GROUP_INVALID);
    }
    r->waiting=true;r->result.status=MB_GROUP_RUNNING;return MB_GROUP_RUNNING;
}
#if MB_M_READ
static int decode(MbMasterGroupRun *r,const MbMasterResult *answer)
{
    MB_M_PLAN(r,plan);
    MB_MASTER_LOAD(MbMasterGroup,g,plan->group);MB_M_PART(r,plan,r->part,p);
    size_t offset=g->publication==MB_GROUP_PUBLISH_COMPLETE?p->stage_base:0;
    return decode_fields(g->function,g->fields,p->first,p->count,p->address,r->device,
        offset?r->workspace+offset:r->workspace,answer->pdu+2);
}
static MbMasterGroupStatus publish(MbMasterGroupRun *r)
{
    MB_M_PLAN(r,plan);
    MB_MASTER_LOAD(MbMasterGroup,g,plan->group);MB_M_PART(r,plan,r->part,p);
    MbMasterPublication info;int status;
    memset(&info,0,sizeof(info));info.fields=g->fields;info.function=g->function;
    info.first=g->publication==MB_GROUP_PUBLISH_COMPLETE?0:p->first;
    info.count=g->publication==MB_GROUP_PUBLISH_COMPLETE?g->field_count:p->count;
    info.path=r->result.path;info.token=r->result.operation.token;
    info.generation=r->result.operation.generation;info.version=r->version;
    info.completed_us=r->result.operation.completed_us;
    r->notifying=true;
    status=publish_fields(MB_M_ACCESS(r),r->workspace,&info
#if defined(MB_FEATURE_MASTER_PUBLISH_HOOK)
        ,r->publish_hook,r->publish_ctx
#endif
    );r->notifying=false;
    if(status==1) return MB_GROUP_RUNNING;
    if(status==2) return finish_group(r,MB_GROUP_STALE);
    r->publishing=false;r->result.published=(uint16_t)(r->result.published+info.applied);
    if(r->published) {r->notifying=true;r->published(r->notify_ctx,&r->result);r->notifying=false;}
    return MB_GROUP_MORE;
}
#endif
MbMasterGroupStatus mbMasterGroupPoll(MbMasterGroupRun *r,uint32_t now)
{
    MbMasterResult answer;bool expired;
    if(!r || !r->active) return r?r->result.status:MB_GROUP_INVALID;
    MB_M_PLAN(r,plan);
    if(r->notifying) return MB_GROUP_RUNNING;
#if MB_M_READ
    MB_MASTER_LOAD(MbMasterGroup,g,plan->group);
#endif
    expired=(uint32_t)(now-r->started_us)>=r->timeout_us;
    if(r->waiting) {
        if(expired || r->cancelled) mbMasterCancel(r->endpoint.master,now);
        mbMasterPoll(r->endpoint.master,now);
        if(!mbMasterTakeResult(r->endpoint.master,&answer)) return MB_GROUP_RUNNING;
        r->waiting=false;r->result.operation=answer;r->result.operation.pdu=NULL;r->result.operation.pdu_size=0;
        if(answer.outcome!=MB_MASTER_SUCCESS && answer.outcome!=MB_MASTER_UNCONFIRMED) {
            mbMasterReleaseResult(r->endpoint.master);
            return finish_group(r,expired?MB_GROUP_EXPIRED:(r->cancelled?MB_GROUP_CANCELLED:MB_GROUP_REMOTE_ERROR));
        }
        ++r->result.completed;
#if MB_M_READ
        if(!is_write(g->function) && !expired && !r->cancelled) {
            int status;r->notifying=true;status=decode(r,&answer);r->notifying=false;
            if(status) {mbMasterReleaseResult(r->endpoint.master);return finish_group(r,MB_GROUP_DECODE_ERROR);}
        }
#endif
        mbMasterReleaseResult(r->endpoint.master);
#if MB_M_READ
        if(!is_write(g->function) && (g->publication==MB_GROUP_PUBLISH_RESPONSE || r->part+1u==plan->count)) r->publishing=true;
#endif
        if(!r->publishing) ++r->part;
    }
    if(expired || r->cancelled) return finish_group(r,expired?MB_GROUP_EXPIRED:MB_GROUP_CANCELLED);
#if MB_M_READ
    if(r->publishing) {MbMasterGroupStatus s=publish(r);if(s!=MB_GROUP_MORE) return s;++r->part;}
#endif
    if(r->part==plan->count) return finish_group(r,MB_GROUP_DONE);
    r->result.status=MB_GROUP_MORE;return MB_GROUP_MORE;
}
void mbMasterGroupCancel(MbMasterGroupRun *r,uint32_t now)
{
    if(!r || !r->active || r->notifying) return;
    r->cancelled=true;if(r->waiting) mbMasterCancel(r->endpoint.master,now);
}
#endif
