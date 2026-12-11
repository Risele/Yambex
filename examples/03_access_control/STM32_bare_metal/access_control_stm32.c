#include <stdint.h>
#include "yambex.h"

extern void YambexPlatform_UartWrite(const uint8_t* data, uint16_t length);
extern uint32_t YambexPlatform_Millis(void);

static uint16_t g_access_code_shadow = 0u;
static uint16_t g_protected_setpoint = 500u;
static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[96];
static uint8_t g_rx[96];
static uint16_t g_rx_len = 0u;
static uint32_t g_last_rx_ms = 0u;

static int write_access_code(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t pass, void* ctx)
{
    MbBase* mb = (MbBase*)ctx;
    (void)base_addr;
    (void)offset;
    if (!mb || !in || words != 1u) {
        return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    }
    if (MB_SETTER_SHOULD_VALIDATE(pass) && in->u16 != 1234u) {
        return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    }
    if (MB_SETTER_SHOULD_APPLY(pass)) {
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

static MbSendStatus modbus_send(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    if (data && length != 0u) {
        YambexPlatform_UartWrite(data, length);
    }
    return MB_SEND_OK;
}

int YambexAccessExample_Init(void)
{
    MbTableRefs refs = mbTableRefsInit();
    if (mbInit(&g_mb, 1u, g_tx, (uint16_t)sizeof(g_tx), modbus_send, NULL, &g_mb) != 0) {
        return -1;
    }
    mbSetReadAccessTimeoutForLevel(&g_mb, 1u, 200u);
    mbSetWriteAccessTimeoutForLevel(&g_mb, 1u, 200u);
    mbTableRefsSetHoldingRegs(&refs,
                              MB_TABLE_ARRAY(g_holdings),
                              MB_TABLE_ARRAY(g_access),
                              MB_TABLE_ARRAY(g_checks));
    return mbBuildAndBindMap(&g_mb, &g_map, &refs);
}

void YambexAccessExample_OnRxByte(uint8_t byte_value)
{
    if (g_rx_len >= (uint16_t)sizeof(g_rx)) {
        g_rx_len = 0u;
    }
    g_rx[g_rx_len++] = byte_value;
    g_last_rx_ms = YambexPlatform_Millis();
}

void YambexAccessExample_Poll(void)
{
    uint32_t now = YambexPlatform_Millis();
    if (g_rx_len != 0u && (uint32_t)(now - g_last_rx_ms) >= 3u) {
        mbProcessFrame(&g_mb, g_rx, g_rx_len);
        g_rx_len = 0u;
    }
    mbAccessTimeoutTick(&g_mb);
}
