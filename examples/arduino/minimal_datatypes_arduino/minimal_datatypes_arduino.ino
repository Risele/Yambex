/*
 * Minimal Arduino-side example with all register datatypes.
 *
 * This sketch mirrors the PC example and exposes the Modbus RTU slave over
 * NeoSWSerial while keeping the hardware Serial port for logging:
 *   - one direct item and one getter/setter item per datatype
 *   - MB_TYPE_STRING used for string registers
 *   - access levels changed by writing one or two ASCII symbols to a string register
 */

#include <Arduino.h>
#include <NeoSWSerial.h>

#include "modbus_map.h"
#define YAMBEX_MCU_LOG_IMPLEMENTATION
#include "yambex/mcu_log.h"

static const uint8_t MODBUS_RX_PIN = 8u;
static const uint8_t MODBUS_TX_PIN = 9u;
static NeoSWSerial g_modbus_serial(MODBUS_RX_PIN, MODBUS_TX_PIN);

void UART_WriteBytes(const uint8_t* data, uint16_t len)
{
    if (!data || len == 0u) {
        return;
    }
    Serial.write(data, len);
}

static MbBase g_mb;
static uint8_t g_output_buffer[256];
static uint8_t g_rx_buffer[256];
static uint16_t g_rx_length = 0u;
static unsigned long g_last_rx_byte_ms = 0ul;
static const unsigned long MODBUS_BAUD = 9600ul;
static const unsigned long MODBUS_FRAME_GAP_MS = 5ul;

enum {
    ARDUINO_FRAME_RX = 0,
    ARDUINO_FRAME_TX = 1
};

static void arduino_dump_frame(uint8_t direction, const uint8_t* data, uint16_t length)
{
    uint16_t i;

    Serial.print((direction == ARDUINO_FRAME_TX) ? F("TX: ") : F("RX: "));
    if (!data || length == 0u) {
        Serial.println(F("<none>"));
        return;
    }
    for (i = 0u; i < length; i++) {
        if (i != 0u) {
            Serial.print(' ');
        }
        if (data[i] < 0x10u) {
            Serial.print('0');
        }
        Serial.print(data[i], HEX);
    }
    Serial.println();
}

static MbSendStatus arduino_send(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    uint16_t i;

    if (!data || length == 0u) {
        return MB_SEND_FAILED;
    }

    for (i = 0u; i < length; i++) {
        g_modbus_serial.write(data[i]);
    }
    g_modbus_serial.flush();
    arduino_dump_frame(ARDUINO_FRAME_TX, data, length);
    return MB_SEND_OK;
}

void setup(void)
{
    Serial.begin(115200);
    while (!Serial) {
    }
    g_modbus_serial.begin(MODBUS_BAUD);

    mbInit(&g_mb,
           1u,
           g_output_buffer,
           (uint16_t)sizeof(g_output_buffer),
           arduino_send,
           NULL, arduino_example_get_state());
    arduino_example_bind_map(&g_mb);
    mbSetReadAccessLevel(&g_mb, 0u);
    mbSetWriteAccessLevel(&g_mb, 0u);

    Serial.println(F("Arduino datatype example with direct + callback items per type"));
    Serial.println(F("Modbus RTU is on NeoSWSerial at 9600 baud."));
    Serial.print(F("NeoSWSerial RX pin: "));
    Serial.println(MODBUS_RX_PIN);
    Serial.print(F("NeoSWSerial TX pin: "));
    Serial.println(MODBUS_TX_PIN);
    Serial.println(F("Hardware Serial is reserved for logs at 115200 baud."));
    Serial.println(F("Signal callbacks require access level 1."));
    Serial.println(F("Setters are split by type: numeric, float, string, access."));
    Serial.println(F("Register 44 accepts 1 symbol for read access and an optional 2nd symbol for write access."));
    Serial.println(F("Access symbols use 0-9, then A-Z, limited by MB_ACCESS_LEVEL_MAX."));
    Serial.println(F("Validation example: REG_U16_CB accepts only values <= 1000."));
}

void loop(void)
{
    while (g_modbus_serial.available()) {
        int incoming = g_modbus_serial.read();
        if (incoming < 0) {
            break;
        }

        if (g_rx_length >= sizeof(g_rx_buffer)) {
            Serial.println(F("RX overflow; dropping partial frame."));
            g_rx_length = 0u;
        }

        g_rx_buffer[g_rx_length++] = (uint8_t)incoming;
        g_last_rx_byte_ms = millis();
    }

    if (g_rx_length != 0u && (millis() - g_last_rx_byte_ms) >= MODBUS_FRAME_GAP_MS) {
        arduino_dump_frame(ARDUINO_FRAME_RX, g_rx_buffer, g_rx_length);
        mbProcessFrame(&g_mb, g_rx_buffer, g_rx_length);
        g_rx_length = 0u;
    }
}
