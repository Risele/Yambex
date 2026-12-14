#ifndef YAMBEX_GENERATED_STRUCTURED_APPLICATION_H
#define YAMBEX_GENERATED_STRUCTURED_APPLICATION_H

#include <stdint.h>
#include <yambex.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { GENERATED_SENSOR_COUNT = 3u };

typedef struct {
    GeneratedSensorChannel sensors[GENERATED_SENSOR_COUNT];
} GeneratedPlantState;

typedef struct {
    uint8_t data[128];
    uint16_t length;
} GeneratedStructuredCapture;

extern GeneratedPlantState g_generated_plant;
extern GeneratedStructuredCapture g_generated_structured_capture;

int generatedReadSensorChannel(uint16_t base_addr,
                               uint16_t offset,
                               MbValue* out,
                               uint16_t words,
                               void* ctx);
int generatedWriteSensorChannel(uint16_t base_addr,
                                uint16_t offset,
                                const MbValue* in,
                                uint16_t words,
                                uint8_t is_validation_pass,
                                void* ctx);
MbSendStatus generatedStructuredSend(const uint8_t* data,
                                     uint16_t length,
                                     void* send_ctx);

#ifdef __cplusplus
}
#endif

#endif
