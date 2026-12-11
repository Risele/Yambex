#include <Arduino.h>
#include <yambex.h>
#define YAMBEX_MCU_LOG_IMPLEMENTATION
#include "yambex/mcu_log.h"

#ifndef YAMBEX_STM32_MODBUS_SERIAL
#define YAMBEX_STM32_MODBUS_SERIAL Serial1
#endif

static uint16_t g_access_code_shadow = 0u;
static uint16_t g_protected_setpoint = 500u;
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
    for (uint16_t i = 0u; data && i < length; i++) {
        YAMBEX_STM32_MODBUS_SERIAL.write(data[i]);
    }
    YAMBEX_STM32_MODBUS_SERIAL.flush();
    return MB_SEND_OK;
}

static void bind_map(void)
{
    MbTableRefs refs = mbTableRefsInit();
    mbTableRefsSetHoldingRegs(&refs,
                              MB_TABLE_ARRAY(g_holdings),
                              MB_TABLE_ARRAY(g_access),
                              MB_TABLE_ARRAY(g_checks));
    if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) {
        Serial.println(F("Yambex map build failed"));
    }
}

void setup(void)
{
    Serial.begin(115200);
    YAMBEX_STM32_MODBUS_SERIAL.begin(19200);
    mbInit(&g_mb, 1u, g_tx, (uint16_t)sizeof(g_tx), modbus_send, NULL, &g_mb);
    mbSetReadAccessTimeoutForLevel(&g_mb, 1u, 200u);
    mbSetWriteAccessTimeoutForLevel(&g_mb, 1u, 200u);
    bind_map();
    Serial.println(F("Yambex 03_access_control Arduino STM32"));
}

void loop(void)
{
    while (YAMBEX_STM32_MODBUS_SERIAL.available()) {
        int v = YAMBEX_STM32_MODBUS_SERIAL.read();
        if (v < 0) {
            break;
        }
        if (g_rx_len >= sizeof(g_rx)) {
            g_rx_len = 0u;
        }
        g_rx[g_rx_len++] = (uint8_t)v;
        g_last_rx_ms = millis();
    }
    if (g_rx_len != 0u && (millis() - g_last_rx_ms) >= 3ul) {
        mbProcessFrame(&g_mb, g_rx, g_rx_len);
        g_rx_len = 0u;
    }
    mbAccessTimeoutTick(&g_mb);
}
