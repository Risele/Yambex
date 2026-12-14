#include "application.h"

#include <string.h>

GeneratedPlantState g_generated_plant = {{
    { 101u, 12.5f, 45.25f, 0x11223344u },
    { 102u, -3.25f, 50.5f, 0x55667788u },
    { 103u, 21.75f, 55.0f, 0x99AABBCCu }
}};
GeneratedStructuredCapture g_generated_structured_capture;

static uint16_t sensorIndex(uint16_t offset)
{
    return (uint16_t)(offset / 7u);
}

int generatedReadSensorChannel(uint16_t base_addr,
                               uint16_t offset,
                               MbValue* out,
                               uint16_t words,
                               void* ctx)
{
    GeneratedPlantState* plant = (GeneratedPlantState*)ctx;
    (void)base_addr;
    if (!plant || !out || words != 7u || sensorIndex(offset) >= GENERATED_SENSOR_COUNT) return -1;
    out->generated_sensor_channel = plant->sensors[sensorIndex(offset)];
    return 0;
}

int generatedWriteSensorChannel(uint16_t base_addr,
                                uint16_t offset,
                                const MbValue* in,
                                uint16_t words,
                                uint8_t is_validation_pass,
                                void* ctx)
{
    GeneratedPlantState* plant = (GeneratedPlantState*)ctx;
    uint16_t index = sensorIndex(offset);
    GeneratedSensorChannel next;
    (void)base_addr;
    if (!plant || !in || words != 7u || index >= GENERATED_SENSOR_COUNT) return -1;
    next = in->generated_sensor_channel;
    if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass) &&
        (next.humidity_percent < 0.0f || next.humidity_percent > 100.0f)) return -1;
    if (MB_SETTER_SHOULD_APPLY(is_validation_pass)) plant->sensors[index] = next;
    return 0;
}

MbSendStatus generatedStructuredSend(const uint8_t* data,
                                     uint16_t length,
                                     void* send_ctx)
{
    (void)send_ctx;
    if (!data || length > (uint16_t)sizeof(g_generated_structured_capture.data)) {
        g_generated_structured_capture.length = 0u;
        return MB_SEND_FAILED;
    }
    memcpy(g_generated_structured_capture.data, data, length);
    g_generated_structured_capture.length = length;
    return MB_SEND_OK;
}
