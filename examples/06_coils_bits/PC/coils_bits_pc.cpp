#include <stdint.h>
#include <stdio.h>

#include "yambex.h"
#define YAMBEX_PC_LOG_IMPLEMENTATION
#include "yambex/pc_log.h"
#include "pc_example_transport.h"

static uint8_t g_bool_coils[4] = { 1u, 0u, 1u, 0u };
static uint8_t g_relay_mask = 0x35u;
static uint8_t g_protected_coil = 0u;
static uint8_t g_bool_inputs[4] = { 0u, 1u, 1u, 0u };
static uint8_t g_input_mask = 0xA5u;
static uint8_t g_protected_write_enabled = 0u;

static uint8_t g_tx[96];
static PcExampleCapture g_response;
static MbTableMap g_map;

static int validate_protected_coil(uint16_t addr, void* ctx, uint8_t value)
{
    uint8_t* enabled = (uint8_t*)ctx;

    if (addr != 20u || !enabled) {
        return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    }
    if (value != 0u && *enabled == 0u) {
        return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    }
    return MB_SETTER_OK;
}

static MB_TABLE_PRE MbCoilItem g_coils[] MB_TABLE_POST = {
    COIL_A(0u, MB_BIT_TYPE_BOOL, g_bool_coils, 4u),
    COIL(8u, 8u, MB_BIT_TYPE_BITFIELD8, &g_relay_mask),
    COIL(20u, 1u, MB_BIT_TYPE_BOOL, &g_protected_coil),
};

static MB_TABLE_PRE MbDiscreteInputItem g_discrete_inputs[] MB_TABLE_POST = {
    DI_A(0u, MB_BIT_TYPE_BOOL, g_bool_inputs, 4u),
    DI(8u, 8u, MB_BIT_TYPE_BITFIELD8, &g_input_mask),
};

static MB_TABLE_PRE MbBitAccessRule g_coil_access[] MB_TABLE_POST = {
    ABIT(20u, 1u, 0u, 1u),
};

static MB_TABLE_PRE MbCoilValidationRule g_coil_checks[] MB_TABLE_POST = {
    VCOIL(20u, 1u, validate_protected_coil),
};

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

    mbInit(&mb, 1u, g_tx, (uint16_t)sizeof(g_tx), capture_send, NULL, &g_protected_write_enabled);
    mbTableRefsSetCoils(&refs,
                        MB_TABLE_ARRAY(g_coils),
                        MB_TABLE_ARRAY(g_coil_access),
                        MB_TABLE_ARRAY(g_coil_checks));
    mbTableRefsSetDiscreteInputs(&refs, MB_TABLE_ARRAY(g_discrete_inputs), NULL, 0u);

    if (mbBuildAndBindMap(&mb, &g_map, &refs) != 0) {
        printf("map build failed\n");
        return 1;
    }

    printf("Yambex 06_coils_bits PC\n");

    length = pcExampleMakeReadBits(1u, MB_FC_READ_COILS, 0u, 4u, frame);
    run_request(&mb, "read bool coils 0..3: ", frame, length);

    length = pcExampleMakeReadBits(1u, MB_FC_READ_COILS, 8u, 8u, frame);
    run_request(&mb, "read bit mask coils 8..15: ", frame, length);

    length = pcExampleMakeReadBits(1u, MB_FC_READ_DISCRETE_INPUTS, 0u, 4u, frame);
    run_request(&mb, "read bool DI 0..3: ", frame, length);

    length = pcExampleMakeWriteSingleCoil(1u, 20u, 1u, frame);
    run_request(&mb, "write protected before access: ", frame, length);
    failed |= (g_protected_coil != 0u);

    mbSetWriteAccessLevel(&mb, 1u);
    length = pcExampleMakeWriteSingleCoil(1u, 20u, 1u, frame);
    run_request(&mb, "write protected before enable: ", frame, length);
    failed |= (g_protected_coil != 0u);

    g_protected_write_enabled = 1u;
    length = pcExampleMakeWriteSingleCoil(1u, 20u, 1u, frame);
    run_request(&mb, "write protected after enable: ", frame, length);
    failed |= (g_protected_coil != 1u);

    printf("relay_mask=0x%02X protected=%u\n",
           (unsigned)g_relay_mask,
           (unsigned)g_protected_coil);
    printf("%s\n", failed ? "FAIL" : "OK");
    return failed ? 1 : 0;
}
