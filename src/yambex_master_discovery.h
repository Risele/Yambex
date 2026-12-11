#ifndef YAMBEX_MASTER_DISCOVERY_H
#define YAMBEX_MASTER_DISCOVERY_H
#include "yambex_master_poll.h"
#include "yambex/mb_master_table_port.h"
#if defined(MB_FEATURE_MASTER_DISCOVERY)
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { MB_DISCOVERY_NO_REPLY, MB_DISCOVERY_UNKNOWN, MB_DISCOVERY_UNIQUE,
    MB_DISCOVERY_AMBIGUOUS, MB_DISCOVERY_LINE_ERROR } MbDiscoveryStatus;
typedef struct {
    uint32_t id;
    const MbMasterRequest *probes; /* Only safe FC01..04, no writes. */
    uint16_t probe_count;
    bool (*matches)(void *,uint16_t probe,const uint8_t *pdu,uint16_t size);
    void *ctx;
} MbDiscoveryProfile;
typedef struct { uint16_t next_probe; bool possible; } MbDiscoveryCandidate;
typedef struct {
    uint8_t address;
    MbDiscoveryStatus status;
    uint32_t model_id; /* Only meaningful for UNIQUE. */
    uint16_t candidates;
} MbDiscoveryResult;
typedef struct MbMasterDiscovery MbMasterDiscovery;
struct MbMasterDiscovery {
    const MbDiscoveryProfile *profiles;
    MbDiscoveryCandidate *candidates;
    uint16_t profile_count, known_count, known_index;
    const uint8_t *known;
    uint16_t first,last,cursor;
    uint8_t address;
    bool active,paused,pending,replied,line_error,abort_requested;
    uint64_t deadline_ms,next_offer_ms;
    uint32_t probe_cost_ms,gap_ms;
    MbMasterRequest request;
    /* offer queues ONE ordinary operation. Callback result arrives later. */
    bool (*offer)(void *,uint8_t,const MbMasterRequest *);
    void (*found)(void *,const MbDiscoveryResult *);
    void *ctx;
};
int mbMasterDiscoveryInit(MbMasterDiscovery *,const MbDiscoveryProfile *,uint16_t,
    MbDiscoveryCandidate *,const uint8_t *known,uint16_t known_count,uint8_t first,uint8_t last,
    uint64_t deadline_ms,uint32_t probe_cost_ms,uint32_t minimum_gap_ms,
    bool (*offer)(void *,uint8_t,const MbMasterRequest *),void (*found)(void *,const MbDiscoveryResult *),void *);
void mbMasterDiscoveryStep(MbMasterDiscovery *,uint64_t now_ms);
void mbMasterDiscoveryResult(MbMasterDiscovery *,const MbMasterResult *,uint64_t now_ms);
void mbMasterDiscoveryPause(MbMasterDiscovery *,bool pause);
void mbMasterDiscoveryStop(MbMasterDiscovery *);
#ifdef __cplusplus
}
#endif
#endif
#endif
