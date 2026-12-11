#ifndef EXAMPLE_STATIC_MAP_DEVICE_H
#define EXAMPLE_STATIC_MAP_DEVICE_H
#include "yambex.h"

typedef struct {
    uint8_t status;
    uint16_t unit;
    float threshold;
} SensorData;

typedef struct {
    SensorData sensors[2];
    uint16_t command;
} DeviceData;

#ifdef __cplusplus
extern "C" {
#endif
extern DeviceData deviceData;
MB_DECLARE_MAP(deviceMap);
void configurationWritten(bool success, void* context);
#ifdef __cplusplus
}
#endif
#endif
