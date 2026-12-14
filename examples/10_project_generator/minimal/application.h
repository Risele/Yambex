#ifndef YAMBEX_GENERATED_MINIMAL_APPLICATION_H
#define YAMBEX_GENERATED_MINIMAL_APPLICATION_H

#include <stdint.h>
#include <yambex.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t data[64];
    uint16_t length;
} GeneratedMinimalCapture;

extern uint16_t g_generated_temperature_tenths;
extern float g_generated_temperature_float;
extern GeneratedMinimalCapture g_generated_minimal_capture;

MbSendStatus generatedMinimalSend(const uint8_t* data,
                                  uint16_t length,
                                  void* send_ctx);

#ifdef __cplusplus
}
#endif

#endif
