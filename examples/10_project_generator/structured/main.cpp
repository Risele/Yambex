#include <stdio.h>

#include "application.h"
#include "generated/generated_structured_init.h"

static uint16_t appendCrc(uint8_t* frame, uint16_t length)
{
    uint16_t crc = mbCalculateCrc(frame, length);
    frame[length] = (uint8_t)(crc & 0xFFu);
    frame[length + 1u] = (uint8_t)(crc >> 8);
    return (uint16_t)(length + 2u);
}

static int responseHasValidCrc(void)
{
    uint16_t length = g_generated_structured_capture.length;
    uint16_t expected;
    if (length < 2u) return 0;
    expected = mbCalculateCrc(g_generated_structured_capture.data,
                              (uint16_t)(length - 2u));
    return g_generated_structured_capture.data[length - 2u] == (uint8_t)expected &&
           g_generated_structured_capture.data[length - 1u] == (uint8_t)(expected >> 8);
}

int main(void)
{
    uint8_t frame[32];
    uint16_t length;

    if (generatedStructuredInit() != 0) {
        puts("generated structured init failed");
        return 1;
    }

    frame[0] = 1u;
    frame[1] = MB_FC_READ_HOLDING_REGISTERS;
    frame[2] = 0x01u;
    frame[3] = 0x2Cu;
    frame[4] = 0u;
    frame[5] = 7u;
    length = appendCrc(frame, 6u);
    (void)mbProcessFrame(&g_generated_structured_mb, frame, length);
    if (g_generated_structured_capture.length != 19u ||
        g_generated_structured_capture.data[2] != 14u ||
        g_generated_structured_capture.data[3] != 0u ||
        g_generated_structured_capture.data[4] != 101u ||
        !responseHasValidCrc()) {
        puts("generated structured read failed");
        return 1;
    }

    frame[0] = 1u;
    frame[1] = MB_FC_WRITE_SINGLE_REGISTER;
    frame[2] = 0x01u;
    frame[3] = 0x36u;
    frame[4] = 0x42u;
    frame[5] = 0x6Eu;
    length = appendCrc(frame, 6u);
    (void)mbProcessFrame(&g_generated_structured_mb, frame, length);
    if (g_generated_plant.sensors[1].humidity_percent < 59.49f ||
        g_generated_plant.sensors[1].humidity_percent > 59.51f ||
        g_generated_structured_capture.length != 8u ||
        !responseHasValidCrc()) {
        puts("generated structured write failed");
        return 1;
    }

    puts("generated structured project: OK");
    return 0;
}
