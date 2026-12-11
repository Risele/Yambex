/*
 * Yambex 07_struct_array_callbacks for Arduino AVR.
 *
 * Target idea: Arduino Nano/Uno class board.
 * Modbus RTU uses NeoSWSerial on pins 8/9.
 *
 * Compile the sketch and library core with
 * YAMBEX_USER_TYPES_HEADER=yambex_user_types.h.
 */

#include <Arduino.h>
#include <NeoSWSerial.h>

#include "yambex_user_types.h"
#include <yambex.h>
#define YAMBEX_MCU_LOG_IMPLEMENTATION
#include "yambex/mcu_log.h"

static const uint8_t MODBUS_RX_PIN = 8u;
static const uint8_t MODBUS_TX_PIN = 9u;
static const unsigned long MODBUS_BAUD = 9600ul;
static const unsigned long MODBUS_FRAME_GAP_MS = 5ul;

enum {
    REG_SENSOR_CHANNELS = 300u,
    SENSOR_CHANNEL_WORDS = (unsigned)(sizeof(SensorChannel) / sizeof(uint16_t))
};

static SensorChannel g_sensors[] = {
    { 101u, 12.5f, 45.25f, 0x11223344u },
    { 102u, -3.25f, 50.5f, 0x55667788u },
    { 103u, 21.75f, 55.0f, 0x99AABBCCu }
};

static NeoSWSerial g_modbus_serial(MODBUS_RX_PIN, MODBUS_TX_PIN);
static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[128];
static uint8_t g_rx[128];
static uint16_t g_rx_len = 0u;
static unsigned long g_last_rx_ms = 0ul;

void UART_WriteBytes(const uint8_t* data, uint16_t len)
{
    if (data && len) {
        Serial.write(data, len);
    }
}

static uint16_t sensor_index_from_offset(uint16_t offset)
{
    return (uint16_t)(offset / (uint16_t)SENSOR_CHANNEL_WORDS);
}

static int read_sensor_channel(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    SensorChannel* sensors = (SensorChannel*)ctx;
    uint16_t index = sensor_index_from_offset(offset);
    (void)base_addr;
    (void)words;

    if (!sensors || !out || index >= (uint16_t)(sizeof(g_sensors) / sizeof(g_sensors[0]))) {
        return MB_GETTER_ERROR;
    }

    out->sensor_channel = sensors[index];
    return MB_GETTER_OK;
}

static int write_sensor_channel(uint16_t base_addr,
                                uint16_t offset,
                                const MbValue* in,
                                uint16_t words,
                                uint8_t pass,
                                void* ctx)
{
    SensorChannel* sensors = (SensorChannel*)ctx;
    uint16_t index = sensor_index_from_offset(offset);
    SensorChannel next;
    (void)base_addr;
    (void)words;

    if (!sensors || !in || index >= (uint16_t)(sizeof(g_sensors) / sizeof(g_sensors[0]))) {
        return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    }

    next = in->sensor_channel;
    if (MB_SETTER_SHOULD_VALIDATE(pass) &&
        (next.humidity_percent < 0.0f || next.humidity_percent > 100.0f)) {
        return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    }

    if (MB_SETTER_SHOULD_APPLY(pass)) {
        sensors[index] = next;
    }
    return MB_SETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(REG_SENSOR_CHANNELS,
         (uint16_t)((sizeof(g_sensors) / sizeof(g_sensors[0])) * SENSOR_CHANNEL_WORDS),
         MB_TYPE_EXAMPLE_SENSOR_CHANNEL,
         NULL,
         read_sensor_channel,
         write_sensor_channel),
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

void setup(void)
{
    Serial.begin(115200);
    while (!Serial) {
    }
    g_modbus_serial.begin(MODBUS_BAUD);

    mbInit(&g_mb, 1u, g_tx, (uint16_t)sizeof(g_tx), modbus_send, NULL, g_sensors);
    MbTableRefs refs = mbTableRefsInit();
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) {
        Serial.println(F("Yambex map build failed"));
    }
    Serial.println(F("Yambex 07_struct_array_callbacks Arduino AVR"));
}

void loop(void)
{
    while (g_modbus_serial.available()) {
        int value = g_modbus_serial.read();
        if (value < 0) {
            break;
        }
        if (g_rx_len >= sizeof(g_rx)) {
            g_rx_len = 0u;
        }
        g_rx[g_rx_len++] = (uint8_t)value;
        g_last_rx_ms = millis();
    }

    if (g_rx_len && (millis() - g_last_rx_ms) >= MODBUS_FRAME_GAP_MS) {
        mbProcessFrame(&g_mb, g_rx, g_rx_len);
        g_rx_len = 0u;
    }
}
