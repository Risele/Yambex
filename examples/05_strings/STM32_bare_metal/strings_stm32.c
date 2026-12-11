#include <stdint.h>
#include "yambex.h"

extern void YambexPlatform_UartWrite(const uint8_t* data, uint16_t length);
extern uint32_t YambexPlatform_Millis(void);

static char g_device_name[9] = "NODE";
static char g_batch_label[9] = "B-01";
static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[96], g_rx[96];
static uint16_t g_rx_len = 0u;
static uint32_t g_last_rx_ms = 0u;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG_F(0u, 4u, MB_TYPE_STRING, g_device_name, 1u),
    HREG_F(10u, 4u, MB_TYPE_STRING, g_batch_label, 1u),
};

static MbSendStatus send_modbus(const uint8_t* data, uint16_t len, void* send_ctx)
{
    (void)send_ctx;
    if (!data || len == 0u) {
        return MB_SEND_FAILED;
    }
    YambexPlatform_UartWrite(data, len);
    return MB_SEND_OK;
}

int YambexStringsExample_Init(void)
{
    MbTableRefs refs = mbTableRefsInit();
    if (mbInit(&g_mb, 1u, g_tx, sizeof(g_tx), send_modbus, NULL, NULL) != 0) return -1;
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    return mbBuildAndBindMap(&g_mb, &g_map, &refs);
}

void YambexStringsExample_OnRxByte(uint8_t b)
{
    if (g_rx_len >= sizeof(g_rx)) g_rx_len = 0u;
    g_rx[g_rx_len++] = b;
    g_last_rx_ms = YambexPlatform_Millis();
}

void YambexStringsExample_Poll(void)
{
    uint32_t now = YambexPlatform_Millis();
    if (g_rx_len && (uint32_t)(now - g_last_rx_ms) >= 3u) {
        mbProcessFrame(&g_mb, g_rx, g_rx_len);
        g_rx_len = 0u;
        g_device_name[8] = '\0';
        g_batch_label[8] = '\0';
    }
}
