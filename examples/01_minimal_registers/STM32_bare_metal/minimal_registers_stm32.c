/*
 * Yambex 01_minimal_registers for STM32 bare metal.
 *
 * This file is a platform-facing C skeleton. It does not configure RCC, GPIO,
 * UART, DMA, interrupts, or RS-485 direction pins. The project must implement
 * the platform hooks declared below.
 */

#include <stdint.h>

#include "yambex.h"
#include "yambex/mb_log_format.h"

extern void YambexPlatform_UartWrite(const uint8_t* data, uint16_t length);
extern void YambexPlatform_LogWrite(const uint8_t* data, uint16_t length);
extern uint32_t YambexPlatform_Millis(void);

#if MB_LOG_COMPILE_ACTIVE
static void yambex_log_write_char(void* ctx, char c)
{
    uint8_t byte_value = (uint8_t)c;
    (void)ctx;
    YambexPlatform_LogWrite(&byte_value, 1u);
}

void MB_LogRecord(const MbLogRecord* record)
{
    if (record) {
        mbLogFormatRecord(record, yambex_log_write_char, NULL);
    }
}
#endif

enum {
    REG_TEMPERATURE_TENTHS_C = 0u,
    REG_TEMPERATURE_FLOAT_C = 1u,
    RX_BUFFER_BYTES = 96u,
    TX_BUFFER_BYTES = 96u,
    MODBUS_FRAME_GAP_MS = 3u
};

static uint16_t g_temperature_tenths_c = 235u;
static float g_temperature_c = 23.5f;
static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[TX_BUFFER_BYTES];
static uint8_t g_rx[RX_BUFFER_BYTES];
static uint16_t g_rx_len = 0u;
static uint32_t g_last_rx_ms = 0u;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(REG_TEMPERATURE_TENTHS_C, 1u, MB_TYPE_UINT16, &g_temperature_tenths_c),
    HREG(REG_TEMPERATURE_FLOAT_C, 2u, MB_TYPE_FLOAT, &g_temperature_c),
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

int YambexExample_Init(void)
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

void YambexExample_OnRxByte(uint8_t byte_value)
{
    if (g_rx_len >= (uint16_t)sizeof(g_rx)) {
        g_rx_len = 0u;
    }

    g_rx[g_rx_len++] = byte_value;
    g_last_rx_ms = YambexPlatform_Millis();
}

void YambexExample_Poll(void)
{
    uint32_t now = YambexPlatform_Millis();

    if (g_rx_len != 0u && (uint32_t)(now - g_last_rx_ms) >= MODBUS_FRAME_GAP_MS) {
        mbProcessFrame(&g_mb, g_rx, g_rx_len);
        g_rx_len = 0u;
    }
}

uint16_t YambexExample_GetTemperatureTenthsC(void)
{
    return g_temperature_tenths_c;
}
