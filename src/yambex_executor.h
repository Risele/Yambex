#ifndef YAMBEX_EXECUTOR_H
#define YAMBEX_EXECUTOR_H
/* Protocol-independent optional executor. No Yambex configuration or OS header. */
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { MB_EXEC_WAIT, MB_EXEC_DONE, MB_EXEC_FAILED, MB_EXEC_CANCELLED, MB_EXEC_EXPIRED } MbExecutorStatus;
typedef struct {
    MbExecutorStatus (*start)(void *,uint32_t now_us);
    MbExecutorStatus (*poll)(void *,uint32_t now_us);
    void (*event)(void *,const void *);
    void (*cancel)(void *,uint32_t now_us);
} MbExecutorProtocol;
typedef struct {
    uint64_t id; /* Application-issued non-reused event identity. */
    const MbExecutorProtocol *protocol;
    void *ctx;
    uint32_t enqueued_us, start_timeout_us; /* 0 = no queue deadline. */
    bool (*valid)(void *); /* Optional owner-context logical cancellation check. */
    void (*completed)(void *,uint64_t,MbExecutorStatus);
} MbExecutorJob;
typedef struct {
    void *ctx;
    bool (*send)(void *,const MbExecutorJob *);
    bool (*receive)(void *,MbExecutorJob *);
} MbExecutorQueue;
typedef struct {
    MbExecutorQueue queue;
    MbExecutorJob active;
    bool running, cancelling, draining, notifying;
    uint32_t started, completed, expired;
} MbExecutor;
/* Queue send is the only multi-producer entry. Other APIs have one owner.
 * A successful submission owns a descriptor COPY, not ctx/protocol storage.
 * Stop producers before draining. No callback runs inside a queue operation.
 */
int mbExecutorInit(MbExecutor *,MbExecutorQueue);
bool mbExecutorSubmit(const MbExecutorQueue *,const MbExecutorJob *);
void mbExecutorPoll(MbExecutor *,uint32_t now_us);
void mbExecutorEvent(MbExecutor *,uint64_t job_id,const void *);
void mbExecutorCancelActive(MbExecutor *,uint32_t now_us);
void mbExecutorDrain(MbExecutor *,uint32_t now_us);
#ifdef __cplusplus
}
#endif
#endif
