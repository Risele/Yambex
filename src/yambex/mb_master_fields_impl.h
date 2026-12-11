#if MB_M_READ && MB_M_WRITE
static bool is_write(uint8_t fc) { return fc>=5u; }
#elif MB_M_WRITE
#define is_write(fc) true
#else
#define is_write(fc) false
#endif
#if MB_M_BITS && MB_M_REGS
static bool is_bit(uint8_t fc) { return fc==1u || fc==2u || fc==5u || fc==15u; }
#elif MB_M_BITS
#define is_bit(fc) true
#else
#define is_bit(fc) false
#endif
#if MB_M_REGS
static bool known_type(MbDataType t)
{
#if defined(YAMBEX_MASTER_TYPES)
    return mb_m_words(t)!=0;
#else
    if((unsigned)t<=(unsigned)MB_TYPE_INT64_HGFEDCBA) return true;
    switch(t) {
#define MB_M_KNOWN(symbol,id,native,member,words,to,from) case MB_TYPE_##symbol: return true;
        YAMBEX_USER_TYPES(MB_M_KNOWN)
#undef MB_M_KNOWN
        default:return false;
    }
#endif
}
#endif
static size_t native_size(uint8_t fc,const MbMasterField *f)
{
    (void)fc;
    if(f->flags&MB_FIELD_SKIP) return 0;
#if MB_M_BITS
    if(is_bit(fc)) return 1;
#endif
#if MB_M_REGS
    if(f->flags&MB_FIELD_BYTES) return (size_t)f->words*2u;
    return mb_m_size(f->type,f->words);
#endif
}
static inline int field_valid(uint8_t fc,const MbMasterField *f,uint16_t limit)
{
    size_t size=native_size(fc,f);
    if(!f->words || f->words>limit || (uint32_t)f->address+f->words>65536u) return MB_MASTER_ARGUMENT;
    if(f->flags & ~(MB_FIELD_OFFSET|MB_FIELD_SKIP|MB_FIELD_BREAK|MB_FIELD_BYTES|MB_FIELD_SOURCE|MB_FIELD_HANDLER)) return MB_MASTER_ARGUMENT;
    if(f->flags&MB_FIELD_SKIP) {if(is_write(fc)) return MB_MASTER_ARGUMENT;}
    else {
        if((f->flags&MB_FIELD_SOURCE) && !is_write(fc)) return MB_MASTER_ARGUMENT;
#if defined(YAMBEX_MASTER_TYPES) && MB_M_REGS
        if(!is_bit(fc) && !(f->flags&MB_FIELD_BYTES) && !known_type(f->type)) return MB_MASTER_UNSUPPORTED;
#endif
        if(f->capacity<size || !size) return MB_MASTER_CAPACITY;
#if MB_M_BITS
        if(is_bit(fc)) {if(f->words!=1u || f->type!=MB_TYPE_UINT8 || f->capacity!=1u || (f->flags&MB_FIELD_BYTES)) return MB_MASTER_ARGUMENT;}
#if MB_M_REGS
        else
#endif
#endif
#if MB_M_REGS
        if(!(f->flags&MB_FIELD_BYTES)) {
            if(!known_type(f->type) || f->type==MB_TYPE_STRING ||
               f->words!=mb_m_words(f->type) || size>MB_LONGEST_TYPE_BYTES ||
               (size_t)f->words*2u>MB_LONGEST_TYPE_BYTES) return MB_MASTER_ARGUMENT;
        }
#endif
        if(f->flags&MB_FIELD_HANDLER) {
            if((f->flags&(MB_FIELD_OFFSET|MB_FIELD_BYTES)) || (is_write(fc)?f->get==NULL:f->apply==NULL)) return MB_MASTER_ARGUMENT;
        } else if(!(f->flags&MB_FIELD_OFFSET) && !f->data) return MB_MASTER_ARGUMENT;
    }
    return MB_MASTER_OK;
}
static void *field_ptr(MbMasterDevice *d,const MbMasterField *f)
{
    if(f->flags&MB_FIELD_OFFSET) return (uint8_t *)d->data+f->offset;
    return (void *)f->data;
}
static bool field_fits(MbMasterDevice *d,uint8_t fc,const MbMasterField *f)
{
    size_t size=native_size(fc,f);
    return !(f->flags&MB_FIELD_OFFSET) ||
        (d->data && f->offset<=d->data_size && size<=d->data_size-f->offset);
}
#if defined(MB_FEATURE_MASTER_ACCESS_BINDING)
#define MB_M_ACCESS_PARAMS MbMasterDevice *d,const MbMasterAccessBinding *a
#define MB_M_ACCESS_VALUES d,a
#define MB_M_ACCESS(r) (r)->device,(r)->access
static bool access_valid(MB_M_ACCESS_PARAMS) {
    return a ? ((a->try_lock==NULL)==(a->unlock==NULL)) : ((d->try_lock==NULL)==(d->unlock==NULL));
}
static bool lock_data(MB_M_ACCESS_PARAMS) { return a?(!a->try_lock || a->try_lock(a->ctx)):(!d->try_lock || d->try_lock(d->ctx)); }
static void unlock_data(MB_M_ACCESS_PARAMS) { if(a) {if(a->unlock)a->unlock(a->ctx);} else if(d->unlock)d->unlock(d->ctx); }
static bool version_ok(uint32_t v,MB_M_ACCESS_PARAMS) { const uint32_t *p=a?a->version:d->version;return !p || *p==v; }
#else
#define MB_M_ACCESS_PARAMS MbMasterDevice *d
#define MB_M_ACCESS_VALUES d
#define MB_M_ACCESS(r) (r)->device
static bool access_valid(MB_M_ACCESS_PARAMS) { return (d->try_lock==NULL)==(d->unlock==NULL); }
static bool lock_data(MB_M_ACCESS_PARAMS) { return !d->try_lock || d->try_lock(d->ctx); }
static void unlock_data(MB_M_ACCESS_PARAMS) { if(d->unlock)d->unlock(d->ctx); }
static bool version_ok(uint32_t v,MB_M_ACCESS_PARAMS) { return !d->version || *d->version==v; }
#endif
#if MB_M_READ
static int decode_fields(uint8_t fc,const MbMasterField *fields,uint16_t first,uint16_t count,
    uint16_t address,MbMasterDevice *device,uint8_t *workspace,const uint8_t *data)
{
    size_t offset=0;uint16_t i;
    for(i=first;i<first+count;++i) {
        MB_MASTER_LOAD(MbMasterField,f,fields+i);MbValue value;size_t size=native_size(fc,f);
        uint16_t rel=(uint16_t)(f->address-address);
        if(f->flags&MB_FIELD_SKIP) continue;
#if MB_M_READ_REGS
        if(f->flags&MB_FIELD_BYTES) memcpy(workspace+offset,data+2u*rel,size);
        else
#endif
        {
            memset(&value,0,sizeof(value));
#if MB_M_READ_BITS
            if(is_bit(fc)) value.u8=(uint8_t)((data[rel/8u]>>(rel%8u))&1u);
#if MB_M_READ_REGS
            else
#endif
#endif
#if MB_M_READ_REGS
            {
                memcpy(value.bytes,data+2u*rel,(size_t)f->words*2u);
                if(mb_m_from(f->type,value.bytes,f->words)) return -1;
                if(mb_m_activate(f->type,&value,f->words)) return -1;
            }
#endif
            if(f->check && f->check(device->ctx,f,&value)) return -1;
            memcpy(workspace+offset,value.bytes,size);
        }
        offset+=size;
    }
    return 0;
}
static uint16_t apply_fields(uint8_t fc,const MbMasterField *fields,uint16_t first,uint16_t count,
    MbMasterDevice *device,const uint8_t *workspace)
{
    uint16_t i,applied=0;size_t offset=0;
    for(i=first;i<first+count;++i) {
        MB_MASTER_LOAD(MbMasterField,f,fields+i);size_t size=native_size(fc,f);
        if(f->flags&MB_FIELD_SKIP) continue;
        if(f->flags&MB_FIELD_HANDLER) {
            MbValue value;memset(&value,0,sizeof(value));memcpy(value.bytes,workspace+offset,size);
#if MB_M_READ_REGS
            if(!is_bit(fc)) (void)mb_m_activate(f->type,&value,f->words);
#endif
            f->apply(device->ctx,f,&value);
        } else memcpy(field_ptr(device,f),workspace+offset,size);
        offset+=size;++applied;
    }
    return applied;
}
static int publish_fields(MB_M_ACCESS_PARAMS,uint8_t *workspace,MbMasterPublication *info
#if defined(MB_FEATURE_MASTER_PUBLISH_HOOK)
    ,MbMasterPublishHook hook,void *hook_ctx
#endif
    )
{
    if(!lock_data(MB_M_ACCESS_VALUES)) return 1;
    if(!version_ok(info->version,MB_M_ACCESS_VALUES)) {
        unlock_data(MB_M_ACCESS_VALUES);return 2;
    }
    info->applied=apply_fields(info->function,info->fields,info->first,info->count,d,workspace);
#if defined(MB_FEATURE_MASTER_PUBLISH_HOOK)
    if(hook) hook(hook_ctx,info);
#endif
    unlock_data(MB_M_ACCESS_VALUES);return 0;
}
#endif
