#include "mb_sync_patterns.h"

uint8_t mbExampleRequestMutexPre(MbBase* mb,
                                 const MbValidationResult* request,
                                 void* ctx)
{
    MbExampleRequestMutex* sync = (MbExampleRequestMutex*)ctx;

    (void)mb;
    (void)request;
    if (!sync || !sync->try_lock || !sync->unlock || sync->held) {
        return MB_STATUS_SLAVE_DEVICE_BUSY;
    }
    if (!sync->try_lock(sync->ctx)) {
        return MB_STATUS_SLAVE_DEVICE_BUSY;
    }
    sync->held = 1u;
    return MB_STATUS_OK;
}
void mbExampleRequestMutexPost(MbBase* mb,
                               const MbValidationResult* request,
                               void* ctx)
{
    MbExampleRequestMutex* sync = (MbExampleRequestMutex*)ctx;

    (void)mb;
    (void)request;
    if (sync && sync->held) {
        sync->held = 0u;
        sync->unlock(sync->ctx);
    }
}

uint8_t mbExampleRequestSnapshotPre(MbBase* mb,
                                    const MbValidationResult* request,
                                    void* ctx)
{
    MbExampleRequestSnapshot* sync = (MbExampleRequestSnapshot*)ctx;

    (void)mb;
    (void)request;
    if (!sync || !sync->capture || sync->active) {
        return MB_STATUS_SLAVE_DEVICE_BUSY;
    }
    if (!sync->capture(sync->ctx)) {
        return MB_STATUS_SLAVE_DEVICE_BUSY;
    }
    sync->active = 1u;
    return MB_STATUS_OK;
}

void mbExampleRequestSnapshotPost(MbBase* mb,
                                  const MbValidationResult* request,
                                  void* ctx)
{
    MbExampleRequestSnapshot* sync = (MbExampleRequestSnapshot*)ctx;

    (void)mb;
    (void)request;
    if (sync && sync->active) {
        sync->active = 0u;
        if (sync->finish) {
            sync->finish(sync->ctx);
        }
    }
}
