#ifndef YAMBEX_EXAMPLE_ASYNC_LINE_H
#define YAMBEX_EXAMPLE_ASYNC_LINE_H
#include "yambex_master_executor.h"
#if defined(MB_FEATURE_MASTER_GROUPS) && defined(MB_FEATURE_EXECUTOR)
#ifdef __cplusplus
extern "C" {
#endif
typedef struct ExampleLine ExampleLine;
typedef enum { EXAMPLE_GROUP_IDLE, EXAMPLE_GROUP_WAIT_QUEUE, EXAMPLE_GROUP_QUEUED } ExampleGroupState;
typedef struct {
    const MbMasterGroupPlan *plan;
    MbMasterDevice *device;
    const MbMasterEndpoint *endpoint;
    void *workspace;
    size_t workspace_size;
    uint32_t version, timeout_us;
    void *transport_ctx;
    void (*service)(void *,MbMaster *,uint32_t);
    void (*event)(void *,MbMaster *,const void *);
    void *done_ctx;
    void (*done)(void *,const MbMasterGroupResult *);
} ExampleGroupLaunch;
typedef struct {
    ExampleLine *line;
    MbMasterGroupRun run;
    MbMasterGroupJob part;
    MbExecutorJob job;
    ExampleGroupState state;
    bool cancelled,notifying;
    void *done_ctx;
    void (*done)(void *,const MbMasterGroupResult *);
} ExampleGroup;
struct ExampleLine {
    MbExecutor executor;
    MbExecutorQueue queue;
    ExampleGroup *groups;
    uint16_t count,cursor;
    uint64_t next_id;
    uint32_t now_us;
    bool stepping;
};
/* All APIs below belong to ONE line owner, not ISR or concurrent producers.
 * Queue backend is supplied externally; freertos_line.h provides the static one.
 * Contexts, bindings and buffers outlive final done(), not just run.completed.
 * Deliver all queued hardware events before Step. Never reenter Step/events. */
int exampleLineInit(ExampleLine *,MbExecutorQueue,ExampleGroup *,uint16_t count);
int exampleGroupBegin(ExampleGroup *,const ExampleGroupLaunch *,uint32_t now_us);
void exampleGroupCancel(ExampleGroup *);
void exampleLineStep(ExampleLine *,uint32_t now_us);
void exampleLineEvent(ExampleLine *,uint64_t id,const void *event);
/* Other protocols use this allocator too: stale events must not reuse IDs.
 * Returns false on queue-full without taking ownership of the caller context. */
bool exampleLineSubmitOther(ExampleLine *,const MbExecutorJob *,uint32_t now_us,uint64_t *id);
#ifdef __cplusplus
}
#endif
#endif
#endif
