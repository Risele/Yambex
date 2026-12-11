/*
 * Yambex 02_datatypes for STM32 bare metal.
 *
 * This C skeleton shows built-in register data types. For user structures,
 * select a project yambex_user_types.h as shown in the PC variant.
 */

#include <stdint.h>

#include "yambex.h"

extern void YambexPlatform_UartWrite(const uint8_t* data, uint16_t length);
extern uint32_t YambexPlatform_Millis(void);

enum {
    RX_BUFFER_BYTES = 128u,
    TX_BUFFER_BYTES = 128u,
    MODBUS_FRAME_GAP_MS = 3u
};

static uint8_t g_mode = 2u;
static uint16_t g_pressure_kpa = 1013u;
static uint32_t g_pulse_count = 0x01020304u;
static float g_temperature_c = 24.5f;
static char g_device_name[9] = "PUMP-01";
static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[TX_BUFFER_BYTES];
static uint8_t g_rx[RX_BUFFER_BYTES];
static uint16_t g_rx_len = 0u;
static uint32_t g_last_rx_ms = 0u;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT8, &g_mode),
    HREG(1u, 1u, MB_TYPE_UINT16, &g_pressure_kpa),
    HREG_F(2u, 2u, MB_TYPE_UINT32, &g_pulse_count, 1u),
    HREG_F(4u, 2u, MB_TYPE_FLOAT, &g_temperature_c, 1u),
    HREG_F(6u, 4u, MB_TYPE_STRING, g_device_name, 1u),
};

static MbSendStatus modbus_send(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    if (!data || length == 0u) {
        return MB_SEND_FAILED;
    }
    YambexPlatform_UartWrite(data, length);
    return MB_SEND_OK;
}

int YambexDatatypesExample_Init(void)
{
    MbTableRefs refs = mbTableRefsInit();

    if (mbInit(&g_mb, 1u, g_tx, (uint16_t)sizeof(g_tx), modbus_send, NULL, NULL) != 0) {
        return -1;
    }

    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) {
        return -1;
    }

    return 0;
}

void YambexDatatypesExample_OnRxByte(uint8_t byte_value)
{
    if (g_rx_len >= (uint16_t)sizeof(g_rx)) {
        g_rx_len = 0u;
    }

    g_rx[g_rx_len++] = byte_value;
    g_last_rx_ms = YambexPlatform_Millis();
}

void YambexDatatypesExample_Poll(void)
{
    uint32_t now = YambexPlatform_Millis();

    if (g_rx_len != 0u && (uint32_t)(now - g_last_rx_ms) >= MODBUS_FRAME_GAP_MS) {
        mbProcessFrame(&g_mb, g_rx, g_rx_len);
        g_rx_len = 0u;
    }
}
