/*
 * Yambex 01_minimal_registers for Arduino STM32.
 *
 * Target idea: BluePill-class board based on STM32F103C8/STM32F103C8T6.
 * The example uses a hardware serial port for Modbus RTU. Select the concrete
 * Serial instance for your board core if `Serial1` is not the required UART.
 */

#include <Arduino.h>

#include <yambex.h>
#define YAMBEX_MCU_LOG_IMPLEMENTATION
#include "yambex/mcu_log.h"

#ifndef YAMBEX_STM32_MODBUS_SERIAL
#define YAMBEX_STM32_MODBUS_SERIAL Serial1
#endif

static const unsigned long MODBUS_BAUD = 19200ul;
static const unsigned long MODBUS_FRAME_GAP_MS = 3ul;

static uint16_t g_temperature_tenths_c = 235u;
static float g_temperature_c = 23.5f;
static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[96];
static uint8_t g_rx[96];
static uint16_t g_rx_len = 0u;
static unsigned long g_last_rx_ms = 0ul;

void UART_WriteBytes(const uint8_t* data, uint16_t len)
{
    if (data && len != 0u) {
        Serial.write(data, len);
    }
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, &g_temperature_tenths_c),
    HREG(1u, 2u, MB_TYPE_FLOAT, &g_temperature_c),
};

static MbSendStatus modbus_send(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    uint16_t i;

    if (!data || length == 0u) {
        return MB_SEND_FAILED;
    }

    for (i = 0u; i < length; i++) {
        YAMBEX_STM32_MODBUS_SERIAL.write(data[i]);
    }
    YAMBEX_STM32_MODBUS_SERIAL.flush();
    return MB_SEND_OK;
}

static void bind_map(void)
{
    MbTableRefs refs = mbTableRefsInit();

    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) {
        Serial.println(F("Yambex map build failed"));
    }
}

void setup(void)
{
    Serial.begin(115200);
    YAMBEX_STM32_MODBUS_SERIAL.begin(MODBUS_BAUD);

    mbInit(&g_mb, 1u, g_tx, (uint16_t)sizeof(g_tx), modbus_send, NULL, NULL);
    bind_map();

    Serial.println(F("Yambex 01_minimal_registers Arduino STM32"));
    Serial.println(F("Holding 0: uint16 temperature in tenths C"));
    Serial.println(F("Holding 1..2: float temperature C"));
}

void loop(void)
{
    while (YAMBEX_STM32_MODBUS_SERIAL.available()) {
        int byte_value = YAMBEX_STM32_MODBUS_SERIAL.read();
        if (byte_value < 0) {
            break;
        }

        if (g_rx_len >= sizeof(g_rx)) {
            g_rx_len = 0u;
        }

        g_rx[g_rx_len++] = (uint8_t)byte_value;
        g_last_rx_ms = millis();
    }

    if (g_rx_len != 0u && (millis() - g_last_rx_ms) >= MODBUS_FRAME_GAP_MS) {
        mbProcessFrame(&g_mb, g_rx, g_rx_len);
        g_rx_len = 0u;
    }
}
