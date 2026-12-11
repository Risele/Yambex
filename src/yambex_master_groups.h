#ifndef YAMBEX_MASTER_GROUPS_H
#define YAMBEX_MASTER_GROUPS_H
#include "yambex_master_fields.h"
#include "yambex/mb_master_table_port.h"
#if defined(MB_FEATURE_MASTER_GROUPS)
#include "yambex_data_types.h"
#include "yambex/mb_field_checks.h"
#include "yambex/mb_table_repeat.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { MB_GROUP_PUBLISH_RESPONSE, MB_GROUP_PUBLISH_COMPLETE } MbMasterPublishMode;
typedef struct {
    const MbMasterField *fields;
    uint16_t field_count;
    uint8_t function; /* Read:1..4. Write:5/6 automatic, 15/16 force multiple. */
    uint16_t max_quantity; /* Zero = protocol limit. Never bypass field boundaries. */
    MbMasterPublishMode publication;
} MbMasterGroup;
struct MbMasterProfile { const MbMasterGroup *groups; uint16_t group_count; };

typedef struct {
    uint16_t first, count, address, quantity;
    uint8_t function;
    size_t stage_base, stage_size;
} MbMasterGroupPart;
typedef struct {
    const MbMasterGroup *group;
    const MbMasterGroupPart *parts;
    uint16_t count;
    size_t workspace_size;
} MbMasterGroupPlan;
typedef enum { MB_GROUP_RUNNING, MB_GROUP_MORE, MB_GROUP_DONE,
    MB_GROUP_INVALID, MB_GROUP_DECODE_ERROR, MB_GROUP_STALE, MB_GROUP_EXPIRED,
    MB_GROUP_CANCELLED, MB_GROUP_REMOTE_ERROR } MbMasterGroupStatus;
typedef struct {
    MbMasterGroupStatus status;
    const void *path;
    uint32_t version;
    uint16_t completed, published, failed_part, unsent;
    MbMasterResult operation; /* pdu is always NULL in stored group result. */
    MbMasterStartStatus start_status; /* Core start failure, or MB_MASTER_OK. */
} MbMasterGroupResult;
typedef struct MbMasterGroupRun {
    const MbMasterGroupPlan *plan;
    MbMasterDevice *device;
    MbMasterEndpoint endpoint;
    uint8_t *workspace;
    uint32_t version, started_us, timeout_us;
    uint16_t part;
    bool active, waiting, publishing, cancelled, notifying;
#if defined(MB_FEATURE_MASTER_STATIC_PLANS)
    bool static_plan;
#endif
    MbMasterGroupResult result;
    void (*published)(void *,const MbMasterGroupResult *);
    void (*completed)(void *,const MbMasterGroupResult *);
    void *notify_ctx;
#if defined(MB_FEATURE_MASTER_ACCESS_BINDING)
    const MbMasterAccessBinding *access;
#endif
#if defined(MB_FEATURE_MASTER_PUBLISH_HOOK)
    MbMasterPublishHook publish_hook;
    void *publish_ctx;
#endif
} MbMasterGroupRun;

/* Group plan and descriptor storage are immutable until all runs finish.
 * Capacity equal to field_count is sufficient; workspace_size is calculated, not allocated.
 * Init run to zero before first use. Each concurrent run needs its own workspace.
 */
/* Returns a table address, not a directly dereferenceable RAM descriptor on AVR. */
const MbMasterGroup *mbMasterProfileGroup(const MbMasterProfile *,uint16_t index);
#if !defined(MB_MASTER_DISABLE_PLAN_BUILDER)
int mbMasterGroupPrepare(MbMasterGroupPlan *,const MbMasterGroup *,MbMasterGroupPart *,uint16_t capacity);
#endif
int mbMasterGroupBegin(MbMasterGroupRun *,const MbMasterGroupPlan *,MbMasterDevice *,
                       const MbMasterEndpoint *,void *workspace,size_t capacity,
                       uint32_t expected_version,uint32_t now_us,uint32_t timeout_us);
#if defined(MB_FEATURE_MASTER_STATIC_PLANS)
/* Both plan and its parts use MB_MASTER_TABLE storage, including AVR Flash. */
int mbMasterGroupBeginStatic(MbMasterGroupRun *,const MbMasterGroupPlan *,MbMasterDevice *,
                       const MbMasterEndpoint *,void *workspace,size_t capacity,
                       uint32_t expected_version,uint32_t now_us,uint32_t timeout_us);
#endif
MbMasterGroupStatus mbMasterGroupStartNext(MbMasterGroupRun *,uint32_t now_us);
MbMasterGroupStatus mbMasterGroupPoll(MbMasterGroupRun *,uint32_t now_us);
void mbMasterGroupCancel(MbMasterGroupRun *,uint32_t now_us);


#ifdef __cplusplus
}
#endif
#include "yambex/mb_master_plan_definition.h"
#endif
#endif
