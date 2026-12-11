#include <Arduino.h>
#include <yambex.h>
#define YAMBEX_MCU_LOG_IMPLEMENTATION
#include "yambex/mcu_log.h"

#ifndef YAMBEX_STM32_MODBUS_SERIAL
#define YAMBEX_STM32_MODBUS_SERIAL Serial1
#endif

typedef struct { uint16_t measurement; uint16_t setpoint; } AppState;
static AppState g_app = { 321u, 400u };
static uint16_t g_setpoint_shadow = 400u;
static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[96], g_rx[96];
static uint16_t g_rx_len = 0u;
static unsigned long g_last_rx_ms = 0ul;

void UART_WriteBytes(const uint8_t* data, uint16_t len) { if (data && len) Serial.write(data, len); }

static int read_measurement(uint16_t a, uint16_t o, MbValue* out, uint16_t w, void* ctx)
{
    AppState* app = (AppState*)ctx; (void)a; (void)o;
    if (!app || !out || w != 1u) return MB_GETTER_ERROR;
    out->u16 = app->measurement; return MB_GETTER_OK;
}

static int write_setpoint(uint16_t a, uint16_t o, const MbValue* in, uint16_t w, uint8_t pass, void* ctx)
{
    AppState* app = (AppState*)ctx; (void)a; (void)o;
    if (!app || !in || w != 1u) return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    if (MB_SETTER_SHOULD_VALIDATE(pass) && in->u16 > 1000u) return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    if (MB_SETTER_SHOULD_APPLY(pass)) app->setpoint = in->u16;
    return MB_SETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, NULL, read_measurement, NULL),
    HREG(1u, 1u, MB_TYPE_UINT16, &g_setpoint_shadow, NULL, write_setpoint),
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
    mbInit(&g_mb, 1u, g_tx, sizeof(g_tx), send_modbus, NULL, &g_app);
    MbTableRefs refs = mbTableRefsInit();
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) Serial.println(F("Yambex map build failed"));
    Serial.println(F("Yambex 04_callbacks Arduino STM32"));
}

void loop(void)
{
    while (YAMBEX_STM32_MODBUS_SERIAL.available()) { int v = YAMBEX_STM32_MODBUS_SERIAL.read(); if (v < 0) break; if (g_rx_len >= sizeof(g_rx)) g_rx_len = 0u; g_rx[g_rx_len++] = (uint8_t)v; g_last_rx_ms = millis(); }
    if (g_rx_len && (millis() - g_last_rx_ms) >= 3ul) { mbProcessFrame(&g_mb, g_rx, g_rx_len); g_rx_len = 0u; }
}
