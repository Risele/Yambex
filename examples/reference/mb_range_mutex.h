#ifndef MB_EXAMPLE_RANGE_MUTEX_H
#define MB_EXAMPLE_RANGE_MUTEX_H
#include "mb_sync_patterns.h"

#ifdef __cplusplus
extern "C" {
#endif
/* Application example, not a new library descriptor. One unique mutex per
 * entry, in a common acquisition order for every port and producer. */
typedef struct {
    MbRequestArea area;
    uint16_t first_addr, last_addr;
    MbExampleTryLockFn try_lock;
    MbExampleUnlockFn unlock;
    void* ctx;
} MbExampleDataGroup;
typedef struct {
    const MbExampleDataGroup* groups; /* Immutable, directly addressable. */
    uint8_t count;                    /* 1..32; validated before any lock. */
    uint32_t held;                    /* Per port, initially zero. */
} MbExampleRangeMutex;

#if defined(MB_FEATURE_REQUEST_HOOKS)
uint8_t mbExampleRangeMutexPre(MbBase*, const MbValidationResult*, void*);
void mbExampleRangeMutexPost(MbBase*, const MbValidationResult*, void*);
#endif
#ifdef __cplusplus
}
#endif
#endif
