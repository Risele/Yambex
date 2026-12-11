/*
 * Minimal Arduino-side example with two holding-register items:
 *   - register 0: uint16 counter
 *   - register 1..2: float temperature
 *
 * This sketch keeps transport/setup code visible while the register map stays
 * in a tiny sibling .cpp file.
 */

#include <Arduino.h>
#include <NeoSWSerial.h>

#include "minimal_two_registers_map.h"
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
static uint8_t g_output_buffer[96];
static uint8_t g_rx_buffer[96];
static uint16_t g_rx_length = 0u;
static unsigned long g_last_rx_byte_ms = 0ul;
#ifndef ARDUINO_MINIMAL_MODBUS_BAUD
#define ARDUINO_MINIMAL_MODBUS_BAUD 9600ul
#endif
static const unsigned long MODBUS_BAUD = ARDUINO_MINIMAL_MODBUS_BAUD;
static const unsigned long MODBUS_FRAME_GAP_MS = 5ul;
enum {
    RX = 0,
    TX = 1
};

static void arduino_minimal_dump_frame(uint8_t direction, const uint8_t* data, uint16_t length)
{
    uint16_t i;

    Serial.print((direction == TX) ? F("TX: ") : F("RX: "));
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

static MbSendStatus arduino_minimal_send(const uint8_t* data, uint16_t length, void* send_ctx)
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
    arduino_minimal_dump_frame(TX, data, length);
    return MB_SEND_OK;
}

void setup(void)
{
    ArduinoMinimalState* state = arduino_minimal_get_state();

    Serial.begin(115200);
    while (!Serial) {
    }
    g_modbus_serial.begin(MODBUS_BAUD);

    mbInit(&g_mb,
           1u,
           g_output_buffer,
           (uint16_t)sizeof(g_output_buffer),
           arduino_minimal_send,
           NULL, state);
    arduino_minimal_bind_map(&g_mb);

    Serial.println(F("Minimal Arduino Modbus example"));
    Serial.print(F("NeoSWSerial runs Modbus RTU at "));
    Serial.print(MODBUS_BAUD);
    Serial.println(F(" baud."));
    Serial.print(F("NeoSWSerial RX pin: "));
    Serial.println(MODBUS_RX_PIN);
    Serial.print(F("NeoSWSerial TX pin: "));
    Serial.println(MODBUS_TX_PIN);
    Serial.println(F("NeoSWSerial carries Modbus RTU traffic."));
    Serial.println(F("Hardware Serial carries human-readable logs at 115200 baud."));
    Serial.println(F("Register 0 holds uint16 counter."));
    Serial.println(F("Register 1..2 hold float temperature."));
    Serial.print(F("Initial counter: "));
    Serial.println(state->counter);
    Serial.print(F("Initial temperature: "));
    Serial.println(state->temperature_c, 2);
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
        arduino_minimal_dump_frame(RX, g_rx_buffer, g_rx_length);
        mbProcessFrame(&g_mb, g_rx_buffer, g_rx_length);
        g_rx_length = 0u;
    }
}
