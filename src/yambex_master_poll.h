#ifndef YAMBEX_MASTER_POLL_H
#define YAMBEX_MASTER_POLL_H
#include "yambex_master.h"
#if defined(MB_FEATURE_MASTER_POLL)
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    uint16_t failures, failure_limit;
    bool offline, probe_pending;
    uint64_t next_probe_ms, probe_interval_ms;
} MbPollDevice;
typedef struct {
    uint32_t id;
    uint64_t period_ms, next_ms, skipped, starts;
    bool enabled, pending, probe;
    MbPollDevice *device;
    void *ctx;
} MbPollTask;
/* Offer must only enqueue: never call Complete inline. Failure retains task.
 * On success it owns task->ctx until Complete, even for cancelled queue jobs. */
typedef bool (*MbPollOffer)(void *,MbPollTask *);
typedef struct {
    MbPollTask *tasks;
    uint16_t count,cursor;
    MbPollOffer offer;
    void *ctx;
} MbMasterPoller;
int mbMasterPollerInit(MbMasterPoller *,MbPollTask *,uint16_t,MbPollOffer,void *);
uint16_t mbMasterPollerStep(MbMasterPoller *,uint64_t now_ms,uint16_t max_offers);
void mbMasterPollerComplete(MbPollTask *,bool success,uint64_t now_ms);
int mbMasterPollerRequest(MbPollTask *,uint64_t now_ms);
#ifdef __cplusplus
}
#endif
#endif
#endif
