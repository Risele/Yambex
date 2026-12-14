#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "yambex.h"
#include "mb_sync_patterns.h"

typedef struct {
    uint16_t first;
    uint16_t second;
} Pair;

typedef struct {
    Pair live;
    Pair snapshot;
    uint8_t use_snapshot;
    uint8_t getter_calls;
    uint8_t capture_calls;
    uint8_t finish_calls;
    uint8_t lock_calls;
    uint8_t unlock_calls;
} TestState;

static TestState g_state;
static uint8_t g_output[32];
static uint8_t g_capture[32];
static uint16_t g_capture_len;
static MbTableMap g_map;

static int pair_getter(uint16_t base_addr,
                       uint16_t offset,
                       MbValue* out,
                       uint16_t words,
                       void* ctx)
{
    TestState* state = (TestState*)ctx;
    const Pair* source = state->use_snapshot ? &state->snapshot : &state->live;

    (void)offset;
    (void)words;
    out->u16 = base_addr == 0u ? source->first : source->second;
    state->getter_calls++;
    if (state->getter_calls == 1u) {
        state->live.first = 2u;
        state->live.second = 200u;
    }
    return MB_GETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, NULL, pair_getter, NULL),
    HREG(1u, 1u, MB_TYPE_UINT16, NULL, pair_getter, NULL),
};

static MbSendStatus capture_send(const uint8_t* data,
                                 uint16_t length,
                                 void* send_ctx)
{
    (void)send_ctx;
    assert(length <= (uint16_t)sizeof(g_capture));
    memcpy(g_capture, data, length);
    g_capture_len = length;
    return MB_SEND_OK;
}

static uint16_t append_crc(uint8_t* frame, uint16_t length)
{
    uint16_t crc = mbCalculateCrc(frame, length);
    frame[length] = (uint8_t)(crc & 0xFFu);
    frame[(uint16_t)(length + 1u)] = (uint8_t)(crc >> 8);
    return (uint16_t)(length + 2u);
}

static MbProcessResult read_pair(MbBase* mb)
{
    uint8_t frame[8] = { 1u, MB_FC_READ_HOLDING_REGISTERS,
                         0u, 0u, 0u, 2u, 0u, 0u };

    g_capture_len = 0u;
    return mbProcessFrame(mb, frame, append_crc(frame, 6u));
}

static uint8_t snapshot_capture(void* ctx)
{
    TestState* state = (TestState*)ctx;

    /* A real application protects only this short copy with its ISR/RTOS
     * primitive. The Modbus core owns neither the storage nor the lock. */
    state->snapshot = state->live;
    state->use_snapshot = 1u;
    state->getter_calls = 0u;
    state->capture_calls++;
    return 1u;
}

static void snapshot_finish(void* ctx)
{
    TestState* state = (TestState*)ctx;

    state->use_snapshot = 0u;
    state->finish_calls++;
}

static uint8_t try_lock(void* ctx)
{
    TestState* state = (TestState*)ctx;
    state->lock_calls++;
    return 1u;
}

static void unlock(void* ctx)
{
    TestState* state = (TestState*)ctx;
    state->unlock_calls++;
}

int main(void)
{
    MbBase mb;
    MbTableRefs refs = mbTableRefsInit();
    MbExampleRequestSnapshot snapshot_sync = {
        snapshot_capture, snapshot_finish, &g_state, 0u
    };
    MbExampleRequestMutex mutex_sync = { try_lock, unlock, &g_state, 0u };
    MbProcessResult result;

    assert(mbInit(&mb,
                  1u,
                  g_output,
                  (uint16_t)sizeof(g_output),
                  capture_send,
                  NULL,
                  &g_state) == 0);
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    assert(mbBuildAndBindMap(&mb, &g_map, &refs) == 0);

    memset(&g_state, 0, sizeof(g_state));
    g_state.live.first = 1u;
    g_state.live.second = 100u;
    result = read_pair(&mb);
    assert(result.outcome == MB_PROCESS_RESPONSE_ACCEPTED);
    assert(g_capture_len == 9u);
    assert(g_capture[3] == 0u && g_capture[4] == 1u);
    assert(g_capture[5] == 0u && g_capture[6] == 200u);

    memset(&g_state, 0, sizeof(g_state));
    g_state.live.first = 1u;
    g_state.live.second = 100u;
    assert(mbSetPreRequestHook(&mb,
                               mbExampleRequestSnapshotPre,
                               &snapshot_sync) == 0);
    assert(mbSetPostRequestHook(&mb,
                                mbExampleRequestSnapshotPost,
                                &snapshot_sync) == 0);
    result = read_pair(&mb);
    assert(result.outcome == MB_PROCESS_RESPONSE_ACCEPTED);
    assert(g_capture[3] == 0u && g_capture[4] == 1u);
    assert(g_capture[5] == 0u && g_capture[6] == 100u);
    assert(g_state.capture_calls == 1u && g_state.finish_calls == 1u);
    assert(!snapshot_sync.active && !g_state.use_snapshot);

    assert(mbSetPreRequestHook(&mb, mbExampleRequestMutexPre, &mutex_sync) == 0);
    assert(mbSetPostRequestHook(&mb, mbExampleRequestMutexPost, &mutex_sync) == 0);
    g_state.getter_calls = 0u;
    result = read_pair(&mb);
    assert(result.outcome == MB_PROCESS_RESPONSE_ACCEPTED);
    assert(g_state.lock_calls == 1u && g_state.unlock_calls == 1u);
    assert(!mutex_sync.held);
    return 0;
}

