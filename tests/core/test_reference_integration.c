#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "yambex.h"
#include "mb_sync_patterns.h"
#include "mb_tcp_accumulator.h"

static uint16_t g_holding = 0x1234u;
static uint8_t g_output[260];
static uint8_t g_sent[260];
static uint16_t g_sent_length;
static unsigned g_lock_calls;
static unsigned g_unlock_calls;
static unsigned g_failures;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, &g_holding),
};

void MB_LogRecord(const MbLogRecord* rec)
{
    (void)rec;
}

static MbSendStatus send_frame(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    g_sent_length = length;
    if (length <= (uint16_t)sizeof(g_sent)) {
        memcpy(g_sent, data, length);
    }
    return MB_SEND_OK;
}

static uint8_t try_lock_counter(void* ctx)
{
    (void)ctx;
    g_lock_calls++;
    return 1u;
}

static void unlock_counter(void* ctx)
{
    (void)ctx;
    g_unlock_calls++;
}

static void check(int condition, const char* message)
{
    if (condition) {
        printf("  [PASS] %s\n", message);
    } else {
        printf("  [FAIL] %s\n", message);
        g_failures++;
    }
}

static void setup_mb(MbBase* mb, MbTableMap* map)
{
    MbTableRefs refs = mbTableRefsInit();

    mbInit(mb, 1u, g_output, (uint16_t)sizeof(g_output), send_frame, NULL, NULL);
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    mbBuildAndBindMap(mb, map, &refs);
}

static uint16_t make_rtu_fc3(uint8_t* frame)
{
    uint16_t crc;

    frame[0] = 1u;
    frame[1] = MB_FC_READ_HOLDING_REGISTERS;
    frame[2] = 0u;
    frame[3] = 0u;
    frame[4] = 0u;
    frame[5] = 1u;
    crc = mbCalculateCrc(frame, 6u);
    frame[6] = (uint8_t)crc;
    frame[7] = (uint8_t)(crc >> 8);
    return 8u;
}

static void test_tcp_accumulator(void)
{
    static const uint8_t request[] = {
        0x12u, 0x34u, 0u, 0u, 0u, 6u, 1u,
        MB_FC_READ_HOLDING_REGISTERS, 0u, 0u, 0u, 1u
    };
    MbBase mb;
    MbTableMap map;
    MbExampleTcpAccumulator accumulator;
    uint8_t input[260];
    uint16_t i;
    MbExampleTcpFeedResult result = MB_EXAMPLE_TCP_MORE;

    setup_mb(&mb, &map);
    check(mbSetProtocolMode(&mb, MB_MODE_TCP) == 0,
          "TCP mode request is accepted");
    mbExampleTcpAccumulatorInit(&accumulator, input, (uint16_t)sizeof(input));

    for (i = 0u; i < (uint16_t)sizeof(request); i++) {
        result = mbExampleTcpAccumulatorFeed(&accumulator, request[i]);
        if (i + 1u < (uint16_t)sizeof(request)) {
            check(result == MB_EXAMPLE_TCP_MORE, "TCP accumulator waits for the complete ADU");
        }
    }
    check(result == MB_EXAMPLE_TCP_FRAME_READY, "MBAP Length completes one TCP ADU");
    check(mbExampleTcpAccumulatorFeed(&accumulator, 0u) == MB_EXAMPLE_TCP_BUSY,
          "Ready TCP frame is not overwritten before consumption");
    g_sent_length = 0u;
    check(mbExampleTcpAccumulatorProcess(&accumulator, &mb) == 0,
          "Complete TCP ADU is passed to Yambex");
    check(g_sent_length == 11u && g_sent[7] == MB_FC_READ_HOLDING_REGISTERS &&
              g_sent[9] == 0x12u && g_sent[10] == 0x34u,
          "TCP accumulator path produces the expected response");
    check(accumulator.length == 0u && accumulator.expected_length == 0u,
          "TCP accumulator resets after processing");

    mbExampleTcpAccumulatorReset(&accumulator);
    for (i = 0u; i < 5u; i++) {
        (void)mbExampleTcpAccumulatorFeed(&accumulator, 0u);
    }
    check(mbExampleTcpAccumulatorFeed(&accumulator, 1u) == MB_EXAMPLE_TCP_INVALID_LENGTH,
          "Invalid MBAP Length is rejected and reset");
}

static void test_locking_patterns(void)
{
    MbBase mb;
    MbTableMap map;
    MbExampleRequestMutex request_mutex;
    uint8_t frame[8];
    uint16_t length;

    setup_mb(&mb, &map);
    request_mutex.try_lock = try_lock_counter;
    request_mutex.unlock = unlock_counter;
    request_mutex.ctx = NULL;
    request_mutex.held = 0u;
    check(mbSetPreRequestHook(&mb, mbExampleRequestMutexPre, &request_mutex) == 0 &&
          mbSetPostRequestHook(&mb, mbExampleRequestMutexPost, &request_mutex) == 0,
          "Application-storage request mutex installs");

    g_lock_calls = 0u;
    g_unlock_calls = 0u;
    length = make_rtu_fc3(frame);
    mbProcessFrame(&mb, frame, length);
    check(g_lock_calls == 1u && g_unlock_calls == 1u,
          "Valid request keeps pre/post storage lock balanced");

    g_lock_calls = 0u;
    g_unlock_calls = 0u;
    frame[7] ^= 1u;
    mbProcessFrame(&mb, frame, length);
    check(g_lock_calls == 0u && g_unlock_calls == 0u,
          "Bad frame does not enter application-storage hooks");

    check(mbSetPreRequestHook(&mb, NULL, NULL) == 0 &&
          mbSetPostRequestHook(&mb, NULL, NULL) == 0,
          "Application-storage request mutex clears");
}

int main(void)
{
    printf("Reference integration helpers\n");
    test_tcp_accumulator();
    test_locking_patterns();
    printf("%s\n", g_failures ? "FAIL" : "OK");
    return g_failures ? 1 : 0;
}
