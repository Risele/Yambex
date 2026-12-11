/*
 * Yambex 06_coils_bits for Arduino AVR.
 *
 * Target idea: Arduino Nano/Uno class board.
 * Modbus RTU uses NeoSWSerial on pins 8/9.
 */

#include <Arduino.h>
#include <NeoSWSerial.h>

#include <yambex.h>
#define YAMBEX_MCU_LOG_IMPLEMENTATION
#include "yambex/mcu_log.h"

static const uint8_t MODBUS_RX_PIN = 8u;
static const uint8_t MODBUS_TX_PIN = 9u;
static const unsigned long MODBUS_BAUD = 9600ul;
static const unsigned long MODBUS_FRAME_GAP_MS = 5ul;

static NeoSWSerial g_modbus_serial(MODBUS_RX_PIN, MODBUS_TX_PIN);

static uint8_t g_bool_coils[4] = { 1u, 0u, 1u, 0u };
static uint8_t g_relay_mask = 0x35u;
static uint8_t g_protected_coil = 0u;
static uint8_t g_bool_inputs[4] = { 0u, 1u, 1u, 0u };
static uint8_t g_input_mask = 0xA5u;
static uint8_t g_protected_write_enabled = 0u;

static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[96];
static uint8_t g_rx[96];
static uint16_t g_rx_len = 0u;
static unsigned long g_last_rx_ms = 0ul;

static int validate_protected_coil(uint16_t addr, void* ctx, uint8_t value)
{
    uint8_t* enabled = (uint8_t*)ctx;
    if (addr != 20u || !enabled) {
        return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    }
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

static MbSendStatus modbus_send(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    if (!data) {
        return MB_SEND_FAILED;
    }
    for (uint16_t i = 0u; i < length; i++) {
        g_modbus_serial.write(data[i]);
    }
    g_modbus_serial.flush();
    return MB_SEND_OK;
}

static void bind_map(void)
{
    MbTableRefs refs = mbTableRefsInit();
    mbTableRefsSetCoils(&refs,
                        MB_TABLE_ARRAY(g_coils),
                        MB_TABLE_ARRAY(g_coil_access),
                        MB_TABLE_ARRAY(g_coil_checks));
    mbTableRefsSetDiscreteInputs(&refs, MB_TABLE_ARRAY(g_discrete_inputs), NULL, 0u);
    if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) {
        Serial.println(F("Yambex map build failed"));
    }
}

void setup(void)
{
    Serial.begin(115200);
    while (!Serial) {
    }
    g_modbus_serial.begin(MODBUS_BAUD);

    mbInit(&g_mb, 1u, g_tx, (uint16_t)sizeof(g_tx), modbus_send, NULL, &g_protected_write_enabled);
    bind_map();
    mbSetWriteAccessLevel(&g_mb, 1u);
    g_protected_write_enabled = 1u;

    Serial.println(F("Yambex 06_coils_bits Arduino AVR"));
}

void loop(void)
{
    while (g_modbus_serial.available()) {
        int byte_value = g_modbus_serial.read();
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
