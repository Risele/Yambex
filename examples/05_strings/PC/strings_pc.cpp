#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "yambex.h"
#define YAMBEX_PC_LOG_IMPLEMENTATION
#include "yambex/pc_log.h"
#include "pc_example_transport.h"

static char g_device_name[9] = "NODE";
static char g_batch_label[9] = "B-01";
static char g_runtime_label[9] = "RUN";
static uint8_t g_tx[96];
static PcExampleCapture g_response;

static int readRuntimeLabel(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    (void)base_addr;
    (void)offset;
    (void)ctx;

    if (!out || words != 4u) {
        return MB_GETTER_ERROR;
    }
    memcpy(out->str, g_runtime_label, 8u);
    return MB_GETTER_OK;
}

static int writeRuntimeLabel(uint16_t base_addr,
                             uint16_t offset,
                             const MbValue* in,
                             uint16_t words,
                             uint8_t is_validation_pass,
                             void* ctx)
{
    (void)base_addr;
    (void)offset;
    (void)ctx;

    if (!in || words != 4u) {
        return MB_SETTER_ERROR;
    }
    if (MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        memcpy(g_runtime_label, in->str, 8u);
        g_runtime_label[8] = '\0';
    }
    return MB_SETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG_F(0u, 4u, MB_TYPE_STRING, g_device_name, 1u),
    HREG_F(10u, 4u, MB_TYPE_STRING, g_batch_label, 1u),
    HREG_F(20u, 4u, MB_TYPE_STRING, g_runtime_label, readRuntimeLabel, writeRuntimeLabel, 1u),
};

static MbTableMap g_map;

static MbSendStatus capture_send(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    pcExampleCaptureStore(&g_response, data, length);
    return MB_SEND_OK;
}

static void run_request(MbBase* mb, const char* label, uint8_t* frame, uint16_t length)
{
    pcExampleRunRequest(mb, frame, length, &g_response);
    pcExampleDumpFrame(label, &g_response);
}

int main(void)
{
    MbBase mb;
    MbTableRefs refs = mbTableRefsInit();
    uint8_t frame[32];
    uint16_t length;
    const uint8_t new_name[8] = { 'Y', 'A', 'M', 'B', 'E', 'X', 0u, 0u };
    const uint8_t new_runtime_label[8] = { 'C', 'A', 'L', 'L', 'B', 'K', 0u, 0u };
    int failed = 0;

    mbInit(&mb, 1u, g_tx, (uint16_t)sizeof(g_tx), capture_send, NULL, NULL);
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    if (mbBuildAndBindMap(&mb, &g_map, &refs) != 0) {
        printf("map build failed\n");
        return 1;
    }

    printf("Yambex 05_strings PC\n");

    length = pcExampleMakeReadHolding(1u, 0u, 4u, frame);
    run_request(&mb, "read device name: ", frame, length);

    length = pcExampleMakeWriteMultipleRegisters(1u, 0u, 4u, new_name, frame);
    run_request(&mb, "write device name: ", frame, length);
    g_device_name[8] = '\0';
    failed |= (strcmp(g_device_name, "YAMBEX") != 0);

    length = pcExampleMakeReadHolding(1u, 0u, 4u, frame);
    run_request(&mb, "read changed name: ", frame, length);

    length = pcExampleMakeReadHolding(1u, 20u, 4u, frame);
    run_request(&mb, "read runtime label: ", frame, length);

    memcpy(g_runtime_label, "DYN-2", 6u);
    length = pcExampleMakeReadHolding(1u, 20u, 4u, frame);
    run_request(&mb, "read changed runtime label: ", frame, length);

    length = pcExampleMakeWriteMultipleRegisters(1u, 20u, 4u, new_runtime_label, frame);
    run_request(&mb, "write runtime label: ", frame, length);
    failed |= (strcmp(g_runtime_label, "CALLBK") != 0);

    printf("device_name=%s batch_label=%s runtime_label=%s\n",
           g_device_name,
           g_batch_label,
           g_runtime_label);
    printf("%s\n", failed ? "FAIL" : "OK");
    return failed ? 1 : 0;
}
