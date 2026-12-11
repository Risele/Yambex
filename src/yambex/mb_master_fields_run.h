/* Compiled once by mb_master_groups.c, also in a fields-only configuration. */
#if MB_M_READ
int mbMasterFieldsCheck(const MbMasterField *fields,uint16_t count,uint8_t fc,
    uint16_t address,uint16_t quantity,MbMasterDevice *device,size_t *required)
{
    uint16_t i;uint32_t next=address;size_t total=0;
    if(!fields || !count || count>256u || !device || !required || !quantity ||
       fc<1u || fc>4u || (uint32_t)address+quantity>65536u) return MB_MASTER_ARGUMENT;
    if(!mbMasterFunctionEnabled(fc)) return MB_MASTER_UNSUPPORTED;
    if(quantity>MB_M_READ_LIMIT(fc)) return MB_MASTER_ARGUMENT;
    for(i=0;i<count;++i) {
        MB_MASTER_LOAD(MbMasterField,f,fields+i);
        int status=field_valid(fc,f,quantity);size_t size=native_size(fc,f);
        if(status) return status;
        if(f->address!=next || (i && (f->flags&MB_FIELD_BREAK))) return MB_MASTER_ARGUMENT;
        if(!field_fits(device,fc,f)) return MB_MASTER_CAPACITY;
        if(size>SIZE_MAX-total) return MB_MASTER_CAPACITY;
        total+=size;next+=f->words;
    }
    if(next!=(uint32_t)address+quantity) return MB_MASTER_ARGUMENT;
    *required=total;return MB_MASTER_OK;
}
int mbMasterFieldsBegin(MbMasterFieldRun *r,MbMaster *master,MbMasterDevice *device,
    const MbMasterField *fields,uint16_t count,void *workspace,size_t capacity,uint32_t version)
{
    size_t required;int status;
    if(!r || r->active || r->notifying) return MB_MASTER_BUSY;
    if(!master || !device || master->taken || (master->state!=MB_MASTER_ACTIVE &&
       master->state!=MB_MASTER_FINISHING && master->state!=MB_MASTER_RESULT)) return MB_MASTER_ARGUMENT;
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
    if(master->custom) return MB_MASTER_UNSUPPORTED;
#endif
    status=mbMasterFieldsCheck(fields,count,master->function,master->address,master->quantity,device,&required);
    if(status) return status;
    if(capacity<required || (required && !workspace)) return MB_MASTER_CAPACITY;
    r->device=device;
    if(!access_valid(MB_M_ACCESS(r))) return MB_MASTER_ARGUMENT;
    r->master=master;r->workspace=(uint8_t *)workspace;r->address=master->address;r->quantity=master->quantity;
    memset(&r->publication,0,sizeof(r->publication));r->publication.fields=fields;r->publication.count=count;
    r->publication.function=master->function;r->publication.version=version;
    r->publication.token=master->token;r->publication.path=master->endpoint.path;
    r->publication.generation=master->endpoint.generation;
    r->outcome=MB_MASTER_SUCCESS;r->exception=0;
    r->staged=false;r->active=true;r->status=MB_FIELDS_WAITING;return MB_MASTER_OK;
}
static MbMasterFieldsStatus finish_fields(MbMasterFieldRun *r,MbMasterFieldsStatus status)
{
    r->active=false;r->master=NULL;r->status=status;return status;
}
MbMasterFieldsStatus mbMasterFieldsPoll(MbMasterFieldRun *r)
{
    int status;
    if(!r) return MB_FIELDS_INVALID;
    if(!r->active || r->notifying) return r->status;
    if(!r->staged) {
        MbMasterResult answer;MbMaster *m=r->master;
        if(m->token!=r->publication.token || m->taken || m->state==MB_MASTER_IDLE ||
           m->state==MB_MASTER_RECOVERING) return finish_fields(r,MB_FIELDS_STALE);
        if(!mbMasterTakeResult(m,&answer)) return MB_FIELDS_WAITING;
        r->outcome=answer.outcome;r->exception=answer.exception;
        r->publication.generation=answer.generation;
        if(answer.outcome!=MB_MASTER_SUCCESS) {
            mbMasterReleaseResult(m);return finish_fields(r,MB_FIELDS_REMOTE_ERROR);
        }
        /* The core validated this exact request. Repeat the slice-size check
           before conversion; never accept an unrelated externally built result. */
        {
            size_t bytes=is_bit(r->publication.function)?(r->quantity+7u)/8u:(size_t)r->quantity*2u;
            if(!answer.pdu || answer.pdu_size!=bytes+2u || answer.pdu[0]!=r->publication.function || answer.pdu[1]!=bytes) {
                mbMasterReleaseResult(m);return finish_fields(r,MB_FIELDS_INVALID);
            }
        }
        r->notifying=true;
        status=decode_fields(r->publication.function,r->publication.fields,0,r->publication.count,
            r->address,r->device,r->workspace,answer.pdu+2);
        r->notifying=false;r->publication.completed_us=answer.completed_us;
        mbMasterReleaseResult(m);r->master=NULL;
        if(status) return finish_fields(r,MB_FIELDS_DECODE_ERROR);
        r->staged=true;
    }
    r->notifying=true;
    status=publish_fields(MB_M_ACCESS(r),r->workspace,&r->publication
#if defined(MB_FEATURE_MASTER_PUBLISH_HOOK)
        ,r->publish_hook,r->publish_ctx
#endif
    );r->notifying=false;
    if(status==1) return MB_FIELDS_WAITING;
    if(status==2) return finish_fields(r,MB_FIELDS_STALE);
    finish_fields(r,MB_FIELDS_DONE);
    if(r->published) {r->notifying=true;r->published(r->notify_ctx,&r->publication);r->notifying=false;}
    return r->status;
}
void mbMasterFieldsCancel(MbMasterFieldRun *r)
{
    if(r && r->active && !r->notifying) (void)finish_fields(r,MB_FIELDS_CANCELLED);
}
#endif
