#include <stdint.h>
#include <stdio.h>

#include "yambex.h"
#define YAMBEX_PC_LOG_IMPLEMENTATION
#include "yambex/pc_log.h"
#include "pc_example_transport.h"

typedef struct {
    uint16_t live_measurement;
    uint16_t setpoint;
    unsigned getter_calls;
    unsigned setter_validate_calls;
    unsigned setter_apply_calls;
} AppState;

static AppState g_app = { 321u, 400u, 0u, 0u, 0u };
static uint16_t g_setpoint_shadow = 400u;
static uint8_t g_tx[96];
static PcExampleCapture g_response;

static int read_measurement(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    AppState* app = (AppState*)ctx;
    (void)base_addr;
    (void)offset;
    if (!app || !out || words != 1u) {
        return MB_GETTER_ERROR;
    }
    app->getter_calls++;
    out->u16 = app->live_measurement;
    return MB_GETTER_OK;
}

static int write_setpoint(uint16_t base_addr,
                          uint16_t offset,
                          const MbValue* in,
                          uint16_t words,
                          uint8_t pass,
                          void* ctx)
{
    AppState* app = (AppState*)ctx;
    (void)base_addr;
    (void)offset;
    if (!app || !in || words != 1u) {
        return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    }
    if (MB_SETTER_SHOULD_VALIDATE(pass)) {
        app->setter_validate_calls++;
        if (in->u16 > 1000u) {
            return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
        }
    }
    if (MB_SETTER_SHOULD_APPLY(pass)) {
        app->setter_apply_calls++;
        app->setpoint = in->u16;
    }
    return MB_SETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, NULL, read_measurement, NULL),
    HREG(1u, 1u, MB_TYPE_UINT16, &g_setpoint_shadow, NULL, write_setpoint),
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

    mbInit(&mb, 1u, g_tx, (uint16_t)sizeof(g_tx), capture_send, NULL, &g_app);
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    if (mbBuildAndBindMap(&mb, &g_map, &refs) != 0) {
        printf("map build failed\n");
        return 1;
    }

    printf("Yambex 04_callbacks PC\n");

    length = pcExampleMakeReadHolding(1u, 0u, 1u, frame);
    run_request(&mb, "read getter value: ", frame, length);
    failed |= (g_app.getter_calls == 0u);

    length = pcExampleMakeWriteSingleRegister(1u, 1u, 650u, frame);
    run_request(&mb, "write valid setpoint: ", frame, length);
    failed |= (g_app.setpoint != 650u);

    length = pcExampleMakeWriteSingleRegister(1u, 1u, 2000u, frame);
    run_request(&mb, "write invalid setpoint: ", frame, length);
    failed |= (g_app.setpoint != 650u);

    printf("getter=%u validate=%u apply=%u setpoint=%u\n",
           g_app.getter_calls,
           g_app.setter_validate_calls,
           g_app.setter_apply_calls,
           (unsigned)g_app.setpoint);
    printf("%s\n", failed ? "FAIL" : "OK");
    return failed ? 1 : 0;
}
