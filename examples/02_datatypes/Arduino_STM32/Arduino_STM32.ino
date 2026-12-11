/*
 * Yambex 02_datatypes for Arduino STM32.
 *
 * Target idea: BluePill-class board based on STM32F103C8/STM32F103C8T6.
 * User structures are shown in the PC variant; on Arduino the project must
 * compile the library core with the same yambex_user_types.h manifest.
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

static uint8_t g_mode = 2u;
static uint16_t g_pressure_kpa = 1013u;
static uint32_t g_pulse_count = 0x01020304u;
static float g_temperature_c = 24.5f;
static char g_device_name[9] = "PUMP-01";
static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[128];
static uint8_t g_rx[128];
static uint16_t g_rx_len = 0u;
static unsigned long g_last_rx_ms = 0ul;

void UART_WriteBytes(const uint8_t* data, uint16_t len)
{
    if (data && len != 0u) {
        Serial.write(data, len);
    }
}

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

    Serial.println(F("Yambex 02_datatypes Arduino STM32"));
    Serial.println(F("Holdings 0..9: uint8, uint16, uint32, float, fixed string"));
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
