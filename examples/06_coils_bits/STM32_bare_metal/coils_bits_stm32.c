#include <stdint.h>
#include "yambex.h"

extern void YambexPlatform_UartWrite(const uint8_t* data, uint16_t length);
extern uint32_t YambexPlatform_Millis(void);

static uint8_t g_bool_coils[4] = { 1u, 0u, 1u, 0u };
static uint8_t g_relay_mask = 0x35u;
static uint8_t g_protected_coil = 0u;
static uint8_t g_bool_inputs[4] = { 0u, 1u, 1u, 0u };
static uint8_t g_input_mask = 0xA5u;
static uint8_t g_protected_write_enabled = 0u;

static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[128], g_rx[128];
static uint16_t g_rx_len = 0u;
static uint32_t g_last_rx_ms = 0u;

static int validate_protected_coil(uint16_t addr, void* ctx, uint8_t value)
{
    uint8_t* enabled = (uint8_t*)ctx;
    if (addr != 20u || !enabled) return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    return (value != 0u && *enabled == 0u) ? MB_SETTER_EXC_ILLEGAL_DATA_VALUE : MB_SETTER_OK;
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

static MbSendStatus send_modbus(const uint8_t* data, uint16_t len, void* send_ctx)
{
    (void)send_ctx;
    if (data && len) YambexPlatform_UartWrite(data, len);
    return MB_SEND_OK;
}

int YambexCoilsBitsExample_Init(void)
{
    MbTableRefs refs = mbTableRefsInit();
    if (mbInit(&g_mb, 1u, g_tx, sizeof(g_tx), send_modbus, NULL, &g_protected_write_enabled) != 0) return -1;
    mbTableRefsSetCoils(&refs,
                        MB_TABLE_ARRAY(g_coils),
                        MB_TABLE_ARRAY(g_coil_access),
                        MB_TABLE_ARRAY(g_coil_checks));
    mbTableRefsSetDiscreteInputs(&refs, MB_TABLE_ARRAY(g_discrete_inputs), NULL, 0u);
    if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) return -1;
    mbSetWriteAccessLevel(&g_mb, 1u);
    g_protected_write_enabled = 1u;
    return 0;
}

void YambexCoilsBitsExample_OnRxByte(uint8_t b)
{
    if (g_rx_len >= sizeof(g_rx)) g_rx_len = 0u;
    g_rx[g_rx_len++] = b;
    g_last_rx_ms = YambexPlatform_Millis();
}

void YambexCoilsBitsExample_Poll(void)
{
    uint32_t now = YambexPlatform_Millis();
    if (g_rx_len && (uint32_t)(now - g_last_rx_ms) >= 3u) {
        mbProcessFrame(&g_mb, g_rx, g_rx_len);
        g_rx_len = 0u;
    }
}
