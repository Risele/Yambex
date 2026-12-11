#include <stdint.h>
#include <stdio.h>

#include "yambex.h"
#define YAMBEX_PC_LOG_IMPLEMENTATION
#include "yambex/pc_log.h"
#include "pc_example_transport.h"

static uint16_t g_access_code_shadow = 0u;
static uint16_t g_protected_setpoint = 500u;
static uint8_t g_tx[96];
static PcExampleCapture g_response;
static MbBase* g_access_mb = NULL;

static int write_access_code(uint16_t base_addr,
                             uint16_t offset,
                             const MbValue* in,
                             uint16_t word_count,
                             uint8_t is_validation_pass,
                             void* ctx)
{
    MbBase* mb = (MbBase*)ctx;
    (void)base_addr;
    (void)offset;

    if (!mb || !in || word_count != 1u) {
        return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    }
    if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass) && in->u16 != 1234u) {
        return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    }
    if (MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        g_access_code_shadow = in->u16;
        mbSetReadAccessLevel(mb, 1u);
        mbSetWriteAccessLevel(mb, 1u);
    }
    return MB_SETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, &g_access_code_shadow, NULL, write_access_code),
    HREG(1u, 1u, MB_TYPE_UINT16, &g_protected_setpoint),
};

static MB_TABLE_PRE MbRegAccessRule g_access[] MB_TABLE_POST = {
    AREG(1u, 1u, 1u, 1u),
};

static MB_TABLE_PRE MbRegValidationRule g_checks[] MB_TABLE_POST = {
    VREG_RANGE_U(1u, 1u, 0u, 1000u),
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
    uint8_t frame[16];
    uint16_t length;
    int failed = 0;

    mbInit(&mb, 1u, g_tx, (uint16_t)sizeof(g_tx), capture_send, NULL, &mb);
    g_access_mb = &mb;
    mbSetReadAccessTimeoutForLevel(&mb, 1u, 2u);
    mbSetWriteAccessTimeoutForLevel(&mb, 1u, 2u);

    mbTableRefsSetHoldingRegs(&refs,
                              MB_TABLE_ARRAY(g_holdings),
                              MB_TABLE_ARRAY(g_access),
                              MB_TABLE_ARRAY(g_checks));
    if (mbBuildAndBindMap(&mb, &g_map, &refs) != 0) {
        printf("map build failed\n");
        return 1;
    }

    printf("Yambex 03_access_control PC\n");
    printf("initial levels read/write=%u/%u\n",
           (unsigned)mbGetReadAccessLevel(&mb),
           (unsigned)mbGetWriteAccessLevel(&mb));

    length = pcExampleMakeReadHolding(1u, 1u, 1u, frame);
    run_request(&mb, "read protected before code: ", frame, length);

    length = pcExampleMakeWriteSingleRegister(1u, 1u, 600u, frame);
    run_request(&mb, "write protected before code: ", frame, length);
    failed |= (g_protected_setpoint != 500u);

    length = pcExampleMakeWriteSingleRegister(1u, 0u, 1234u, frame);
    run_request(&mb, "write access code: ", frame, length);
    failed |= (mbGetReadAccessLevel(&mb) != 1u || mbGetWriteAccessLevel(&mb) != 1u);

    length = pcExampleMakeWriteSingleRegister(1u, 1u, 700u, frame);
    run_request(&mb, "write protected after code: ", frame, length);
    failed |= (g_protected_setpoint != 700u);

    length = pcExampleMakeWriteSingleRegister(1u, 1u, 2000u, frame);
    run_request(&mb, "write invalid protected value: ", frame, length);
    failed |= (g_protected_setpoint != 700u);

    mbAccessTimeoutTick(&mb);
    mbAccessTimeoutTick(&mb);
    printf("levels after timeout ticks read/write=%u/%u\n",
           (unsigned)mbGetReadAccessLevel(&mb),
           (unsigned)mbGetWriteAccessLevel(&mb));
    failed |= (mbGetReadAccessLevel(&mb) != 0u || mbGetWriteAccessLevel(&mb) != 0u);

    (void)g_access_mb;
    printf("%s\n", failed ? "FAIL" : "OK");
    return failed ? 1 : 0;
}
