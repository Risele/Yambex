#include "mb_range_mutex.h"
#if defined(MB_FEATURE_REQUEST_HOOKS)
uint8_t mbExampleRangeMutexPre(MbBase* mb, const MbValidationResult* request, void* ctx)
{
    MbExampleRangeMutex* sync=(MbExampleRangeMutex*)ctx;
    MbRequestAccess access;
    MbRequestAccessStatus status;
    uint8_t i;
    if (!sync || !sync->groups || !sync->count || sync->count>32u || sync->held)
        return MB_STATUS_SLAVE_DEVICE_FAILURE;
    for (i=0; i<sync->count; ++i) {
        const MbExampleDataGroup* g=&sync->groups[i];
        if (!g->try_lock || !g->unlock || g->first_addr>g->last_addr)
            return MB_STATUS_SLAVE_DEVICE_FAILURE;
    }
    status=mbDescribeRequestAccess(mb,request,&access);
    /* Let dispatch return the precise protocol error for bad parameters. */
    if (status==MB_REQUEST_ACCESS_INVALID) return MB_STATUS_OK;
    for (i=0; i<sync->count; ++i) {
        const MbExampleDataGroup* g=&sync->groups[i];
        /* Custom commands have no standard range: conservatively lock all.
         * The product may replace this policy with its custom command mapping. */
        if (status==MB_REQUEST_ACCESS_UNAVAILABLE ||
            (access.area==g->area && access.first_addr<=g->last_addr &&
             (uint32_t)access.first_addr+access.count-1u>=g->first_addr)) {
            if (!g->try_lock(g->ctx)) return MB_STATUS_SLAVE_DEVICE_BUSY;
            sync->held|=UINT32_C(1)<<i;
        }
    }
    return MB_STATUS_OK;
}
void mbExampleRangeMutexPost(MbBase* mb, const MbValidationResult* request, void* ctx)
{
    MbExampleRangeMutex* sync=(MbExampleRangeMutex*)ctx;
    uint8_t i;
    (void)mb; (void)request;
    if (!sync || !sync->groups || sync->count>32u) return;
    /* This also releases a partial acquisition after the pre-hook returned busy. */
    for (i=sync->count; i>0; --i) {
        uint32_t bit=UINT32_C(1)<<(i-1u);
        if (sync->held&bit) {
            sync->held&=~bit;
            sync->groups[i-1u].unlock(sync->groups[i-1u].ctx);
        }
    }
}
#endif
