#include <stdio.h>
#include <string.h>

#include "application.h"
#include "generated/generated_minimal_init.h"

static uint16_t appendCrc(uint8_t* frame, uint16_t length)
{
    uint16_t crc = mbCalculateCrc(frame, length);
    frame[length] = (uint8_t)(crc & 0xFFu);
    frame[length + 1u] = (uint8_t)(crc >> 8);
    return (uint16_t)(length + 2u);
}

static int responseHasValidCrc(void)
{
    uint16_t length = g_generated_minimal_capture.length;
    uint16_t expected;
    if (length < 2u) return 0;
    expected = mbCalculateCrc(g_generated_minimal_capture.data,
                              (uint16_t)(length - 2u));
    return g_generated_minimal_capture.data[length - 2u] == (uint8_t)expected &&
           g_generated_minimal_capture.data[length - 1u] == (uint8_t)(expected >> 8);
}

int main(void)
{
    uint8_t frame[16];
    uint16_t length;

    if (generatedMinimalInit() != 0) {
        puts("generated minimal init failed");
        return 1;
    }

    frame[0] = 1u;
    frame[1] = MB_FC_READ_HOLDING_REGISTERS;
    frame[2] = 0u;
    frame[3] = 0u;
    frame[4] = 0u;
    frame[5] = 3u;
    length = appendCrc(frame, 6u);
    (void)mbProcessFrame(&g_generated_minimal_mb, frame, length);
    if (g_generated_minimal_capture.length != 11u ||
        g_generated_minimal_capture.data[2] != 6u ||
        g_generated_minimal_capture.data[3] != 0u ||
        g_generated_minimal_capture.data[4] != 235u ||
        !responseHasValidCrc()) {
        puts("generated minimal read failed");
        return 1;
    }

    frame[0] = 1u;
    frame[1] = MB_FC_WRITE_SINGLE_REGISTER;
    frame[2] = 0u;
    frame[3] = 0u;
    frame[4] = 0u;
    frame[5] = 250u;
    length = appendCrc(frame, 6u);
    (void)mbProcessFrame(&g_generated_minimal_mb, frame, length);
    if (g_generated_temperature_tenths != 250u ||
        g_generated_minimal_capture.length != 8u ||
        memcmp(g_generated_minimal_capture.data, frame, 6u) != 0 ||
        !responseHasValidCrc()) {
        puts("generated minimal write failed");
        return 1;
    }

    puts("generated minimal project: OK");
    return 0;
}
