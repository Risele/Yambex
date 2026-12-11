#pragma once

#include "yambex.h"

#ifdef __cplusplus
extern "C" {
#endif
/* Application/RTOS adapter functions. Return nonzero after acquiring the
 * lock or producing a coherent snapshot; zero rejects the request as busy. */
typedef uint8_t (*MbExampleTryLockFn)(void* ctx);
typedef void (*MbExampleUnlockFn)(void* ctx);
typedef uint8_t (*MbExampleSnapshotCaptureFn)(void* ctx);
typedef void (*MbExampleSnapshotFinishFn)(void* ctx);

typedef struct {
    MbExampleTryLockFn try_lock;
    MbExampleUnlockFn unlock;
    void* ctx;
    uint8_t held;
} MbExampleRequestMutex;

typedef struct {
    MbExampleSnapshotCaptureFn capture;
    MbExampleSnapshotFinishFn finish;
    void* ctx;
    uint8_t active;
} MbExampleRequestSnapshot;

uint8_t mbExampleRequestMutexPre(MbBase* mb,
                                 const MbValidationResult* request,
                                 void* ctx);
void mbExampleRequestMutexPost(MbBase* mb,
                               const MbValidationResult* request,
                               void* ctx);

uint8_t mbExampleRequestSnapshotPre(MbBase* mb,
                                    const MbValidationResult* request,
                                    void* ctx);
void mbExampleRequestSnapshotPost(MbBase* mb,
                                  const MbValidationResult* request,
                                  void* ctx);

#ifdef __cplusplus
}
#endif
