#ifndef YAMBEX_MASTER_EXECUTOR_H
#define YAMBEX_MASTER_EXECUTOR_H
#include "yambex_master_groups.h"
#include "yambex_executor.h"
#if defined(MB_FEATURE_MASTER_GROUPS)
#ifdef __cplusplus
extern "C" {
#endif
/* One executor job = one group part. Product callback resubmits MORE to tail.
 * On queue-full retain this object and retry submission, never restart the part.
 */
typedef struct {
    MbMasterGroupRun *run;
    void *transport_ctx;
    void (*service)(void *,MbMaster *,uint32_t now_us);
    void (*event)(void *,MbMaster *,const void *);
    bool started;
    MbMasterGroupStatus status;
} MbMasterGroupJob;
extern const MbExecutorProtocol mbMasterGroupProtocol;
#ifdef __cplusplus
}
#endif
#endif
#endif
