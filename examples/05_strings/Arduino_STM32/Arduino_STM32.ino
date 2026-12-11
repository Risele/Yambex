#include <Arduino.h>
#include <yambex.h>
#define YAMBEX_MCU_LOG_IMPLEMENTATION
#include "yambex/mcu_log.h"

#ifndef YAMBEX_STM32_MODBUS_SERIAL
#define YAMBEX_STM32_MODBUS_SERIAL Serial1
#endif

static char g_device_name[9] = "NODE";
static char g_batch_label[9] = "B-01";
static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[96], g_rx[96];
static uint16_t g_rx_len = 0u;
static unsigned long g_last_rx_ms = 0ul;

void UART_WriteBytes(const uint8_t* data, uint16_t len) { if (data && len) Serial.write(data, len); }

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
    for (uint16_t i = 0u; i < len; i++) {
        YAMBEX_STM32_MODBUS_SERIAL.write(data[i]);
    }
    YAMBEX_STM32_MODBUS_SERIAL.flush();
    return MB_SEND_OK;
}

void setup(void)
{
    Serial.begin(115200);
    YAMBEX_STM32_MODBUS_SERIAL.begin(19200);
    mbInit(&g_mb, 1u, g_tx, sizeof(g_tx), send_modbus, NULL, NULL);
    MbTableRefs refs = mbTableRefsInit();
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) Serial.println(F("Yambex map build failed"));
    Serial.println(F("Yambex 05_strings Arduino STM32"));
}

void loop(void)
{
    while (YAMBEX_STM32_MODBUS_SERIAL.available()) { int v = YAMBEX_STM32_MODBUS_SERIAL.read(); if (v < 0) break; if (g_rx_len >= sizeof(g_rx)) g_rx_len = 0u; g_rx[g_rx_len++] = (uint8_t)v; g_last_rx_ms = millis(); }
    if (g_rx_len && (millis() - g_last_rx_ms) >= 3ul) { mbProcessFrame(&g_mb, g_rx, g_rx_len); g_rx_len = 0u; g_device_name[8] = '\0'; g_batch_label[8] = '\0'; }
}
