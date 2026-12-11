/*
 * PC-side multi-instance example.
 *
 * Build:
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/yambex.c -o build/yambex.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_frame.c -o build/mb_frame.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_map.c -o build/mb_map.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_register_pipeline.c -o build/mb_register_pipeline.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_access.c -o build/mb_access.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -Iexamples/pc -c examples/pc/pc_master_side.c -o build/pc_master_side.o
 *   g++ -Wall -Wextra -std=c++11 -Isrc -Iexamples/pc examples/pc/multi_instance_pc.cpp build/yambex.o build/mb_frame.o build/mb_map.o build/mb_bit_pipeline.o build/mb_register_pipeline.o build/mb_access.o build/pc_master_side.o -o build/multi_instance_pc
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "yambex.h"
#define YAMBEX_PC_LOG_IMPLEMENTATION
#include "yambex/pc_log.h"
#include "pc_master_side.h"

typedef struct {
    uint16_t private_value;
} PortState;

static uint16_t g_shared_value = 0x1234u;
static uint16_t g_callback_value_ptr = 0u;
static uint8_t g_out_a[64];
static uint8_t g_out_b[64];
static PcMasterCapture g_tx_a;
static PcMasterCapture g_tx_b;
static PortState g_state_a = { 0x1111u };
static PortState g_state_b = { 0x2222u };

static int private_getter(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx);
static int private_setter(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx);

MB_TABLE_PRE MbHoldingRegItem g_shared_regs[] MB_TABLE_POST = {
    HREG(0, 1, MB_TYPE_UINT16, &g_shared_value),
    HREG(1, 1, MB_TYPE_UINT16, &g_callback_value_ptr, private_getter, private_setter),
};

static MbTableMap g_shared_map;

static int private_getter(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PortState* state = (PortState*)ctx;

    if (base_addr != 1u || offset != 0u || !state || !out || words != 1u) {
        return -1;
    }

    out->u16 = state->private_value;
    return 0;
}

static int private_setter(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PortState* state = (PortState*)ctx;

    if (base_addr != 1u || offset != 0u || !state || !in || words != 1u) {
        return -1;
    }

    if (MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        state->private_value = in->u16;
    }

    return 0;
}

static MbSendStatus capture_a(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    pcMasterCaptureStore(&g_tx_a, data, length);
    return MB_SEND_OK;
}

static MbSendStatus capture_b(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    pcMasterCaptureStore(&g_tx_b, data, length);
    return MB_SEND_OK;
}

int main(void)
{
    MbBase port_a;
    MbBase port_b;
    MbTableRefs refs = mbTableRefsInit();
    uint8_t frame[16];
    uint16_t len;
    int failed = 0;

    static const uint8_t read_shared_a[] = { 1u, MB_FC_READ_HOLDING_REGISTERS, 2u, 0x12u, 0x34u };
    static const uint8_t read_shared_b[] = { 2u, MB_FC_READ_HOLDING_REGISTERS, 2u, 0x12u, 0x34u };
    static const uint8_t write_private_a[] = { 1u, MB_FC_WRITE_SINGLE_REGISTER, 0u, 1u, 0x0Au, 0x0Bu };
    static const uint8_t read_private_a[] = { 1u, MB_FC_READ_HOLDING_REGISTERS, 2u, 0x0Au, 0x0Bu };
    static const uint8_t read_private_b[] = { 2u, MB_FC_READ_HOLDING_REGISTERS, 2u, 0x22u, 0x22u };

    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_shared_regs), NULL, 0u, NULL, 0u);
    if (mbBuildMap(&g_shared_map, &refs) != 0) {
        printf("map build failed\n");
        return 1;
    }

    mbInit(&port_a, 1u, g_out_a, (uint16_t)sizeof(g_out_a), capture_a, NULL, &g_state_a);
    mbInit(&port_b, 2u, g_out_b, (uint16_t)sizeof(g_out_b), capture_b, NULL, &g_state_b);
    mbBindMap(&port_a, &g_shared_map);
    mbBindMap(&port_b, &g_shared_map);

    len = pcMasterMakeReadHolding(1u, 0u, 1u, frame);
    pcMasterRouteRequest(&port_a, frame, len);
    pcMasterRouteRequest(&port_b, frame, len);
    failed |= pcMasterExpectFrame("port A reads shared direct register", &g_tx_a, read_shared_a, 5u);
    failed |= (g_tx_b.length != 0u);

    pcMasterCaptureClear(&g_tx_a);
    pcMasterCaptureClear(&g_tx_b);
    len = pcMasterMakeReadHolding(2u, 0u, 1u, frame);
    pcMasterRouteRequest(&port_a, frame, len);
    pcMasterRouteRequest(&port_b, frame, len);
    failed |= (g_tx_a.length != 0u);
    failed |= pcMasterExpectFrame("port B reads same shared direct register", &g_tx_b, read_shared_b, 5u);

    pcMasterCaptureClear(&g_tx_a);
    pcMasterCaptureClear(&g_tx_b);
    len = pcMasterMakeWriteSingleRegister(1u, 1u, 0x0A0Bu, frame);
    pcMasterRouteRequest(&port_a, frame, len);
    pcMasterRouteRequest(&port_b, frame, len);
    failed |= pcMasterExpectFrame("port A writes private callback register", &g_tx_a, write_private_a, 6u);
    failed |= (g_tx_b.length != 0u);

    pcMasterCaptureClear(&g_tx_a);
    len = pcMasterMakeReadHolding(1u, 1u, 1u, frame);
    pcMasterRouteRequest(&port_a, frame, len);
    failed |= pcMasterExpectFrame("port A reads updated private state", &g_tx_a, read_private_a, 5u);

    pcMasterCaptureClear(&g_tx_b);
    len = pcMasterMakeReadHolding(2u, 1u, 1u, frame);
    pcMasterRouteRequest(&port_b, frame, len);
    failed |= pcMasterExpectFrame("port B keeps separate private state", &g_tx_b, read_private_b, 5u);

    printf("shared=%04X private_a=%04X private_b=%04X\n",
           (unsigned)g_shared_value,
           (unsigned)g_state_a.private_value,
           (unsigned)g_state_b.private_value);

    return failed ? 1 : 0;
}
