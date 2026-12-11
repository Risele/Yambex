#include <stdint.h>
#include <stdio.h>

#include "yambex.h"
#define YAMBEX_PC_LOG_IMPLEMENTATION
#include "yambex/pc_log.h"
#include "pc_example_transport.h"
#include "rx_buffer_transport.h"

enum {
    RX_BUFFER_BYTES = 256u,
    RING_BUFFER_BYTES = 11u,
    FRAME_START_OFFSET = 37u
};

static uint16_t g_temperature_tenths_c = 235u;
static uint8_t g_tx[96];
static PcExampleCapture g_response;
static MbTableMap g_map;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, &g_temperature_tenths_c),
};

static MbSendStatus capture_send(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    pcExampleCaptureStore(&g_response, data, length);
    return MB_SEND_OK;
}

static PcRxBufferResult run_linear_buffer_case(MbBase* mb,
                                               const char* label,
                                               uint8_t* rx,
                                               uint16_t rx_size,
                                               const uint8_t* src_frame,
                                               uint16_t src_len)
{
    pcExampleCaptureClear(&g_response);
    PcRxBufferResult result = pcRxRunLinearBuffer(mb,
                                                  rx,
                                                  rx_size,
                                                  (uint16_t)FRAME_START_OFFSET,
                                                  src_frame,
                                                  src_len);

    printf("%s stream=%s len=%u\n",
           label,
           pcRxStreamStatusName(result.stream.status),
           (unsigned)result.frame_len);
    pcExampleDumpFrame("response: ", &g_response);
    return result;
}

static PcRxBufferResult run_ring_buffer_case(MbBase* mb,
                                             const char* label,
                                             uint8_t* ring,
                                             uint16_t ring_size,
                                             uint8_t* scratch,
                                             uint16_t scratch_size,
                                             const uint8_t* src_frame,
                                             uint16_t src_len,
                                             uint16_t frame_start)
{
    pcExampleCaptureClear(&g_response);
    PcRxBufferResult result = pcRxRunRingBuffer(mb,
                                                ring,
                                                ring_size,
                                                scratch,
                                                scratch_size,
                                                frame_start,
                                                src_frame,
                                                src_len);

    printf("%s stream=%s len=%u copied=%u\n",
           label,
           pcRxStreamStatusName(result.stream.status),
           (unsigned)result.frame_len,
           (unsigned)result.copied);
    pcExampleDumpFrame("response: ", &g_response);
    return result;
}

int main(void)
{
    MbBase mb;
    MbTableRefs refs = mbTableRefsInit();
    uint8_t rx_buffer[RX_BUFFER_BYTES];
    uint8_t ring_buffer[RING_BUFFER_BYTES];
    uint8_t ring_scratch[MB_MAX_RTU_FRAME_SIZE];
    uint8_t frame[16];
    uint16_t frame_len;
    PcRxBufferResult result;
    int failed = 0;

    mbInit(&mb, 1u, g_tx, (uint16_t)sizeof(g_tx), capture_send, NULL, NULL);
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    if (mbBuildAndBindMap(&mb, &g_map, &refs) != 0) {
        printf("map build failed\n");
        return 1;
    }

    printf("Yambex 08_rx_buffer_pipeline PC\n");

    frame_len = pcExampleMakeReadHolding(1u, 0u, 1u, frame);
    result = run_linear_buffer_case(&mb, "valid frame", rx_buffer, (uint16_t)sizeof(rx_buffer), frame, frame_len);
    failed |= (result.stream.status != MB_RTU_STREAM_PROCESSABLE);
    failed |= (g_response.length == 0u);

    frame[0] = 1u;
    frame[1] = MB_FC_READ_HOLDING_REGISTERS;
    frame_len = pcExampleAppendCrc(frame, 2u);
    result = run_linear_buffer_case(&mb, "4-byte supported prefix", rx_buffer, (uint16_t)sizeof(rx_buffer), frame, frame_len);
    failed |= (result.stream.status != MB_RTU_STREAM_NOT_READY);
    failed |= (g_response.length != 0u);

    frame_len = pcExampleMakeReadHolding(9u, 0u, 1u, frame);
    result = run_linear_buffer_case(&mb, "other slave", rx_buffer, (uint16_t)sizeof(rx_buffer), frame, frame_len);
    failed |= (result.stream.status != MB_RTU_STREAM_NOT_FOR_US);
    failed |= (g_response.length != 0u);

    frame_len = pcExampleMakeReadHolding(1u, 0u, 1u, frame);
    frame[frame_len - 1u] ^= 0x55u;
    result = run_linear_buffer_case(&mb, "bad crc", rx_buffer, (uint16_t)sizeof(rx_buffer), frame, frame_len);
    failed |= (result.stream.status != MB_RTU_STREAM_INVALID);
    failed |= (g_response.length != 0u);

    frame_len = pcExampleMakeReadHolding(1u, 0u, 1u, frame);
    result = run_ring_buffer_case(&mb,
                                  "ring wrapped valid frame",
                                  ring_buffer,
                                  (uint16_t)sizeof(ring_buffer),
                                  ring_scratch,
                                  (uint16_t)sizeof(ring_scratch),
                                  frame,
                                  frame_len,
                                  8u);
    failed |= (result.stream.status != MB_RTU_STREAM_PROCESSABLE);
#if defined(MB_FEATURE_FRAME_READER)
    failed |= (result.copied != 0u);
#else
    failed |= (result.copied == 0u);
#endif
    failed |= (g_response.length == 0u);

    printf("%s\n", failed ? "FAIL" : "OK");
    return failed ? 1 : 0;
}
