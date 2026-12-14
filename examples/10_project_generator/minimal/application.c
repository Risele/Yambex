#include "application.h"

#include <string.h>

uint16_t g_generated_temperature_tenths = 235u;
float g_generated_temperature_float = 23.5f;
GeneratedMinimalCapture g_generated_minimal_capture;

MbSendStatus generatedMinimalSend(const uint8_t* data,
                                  uint16_t length,
                                  void* send_ctx)
{
    (void)send_ctx;
    if (!data || length > (uint16_t)sizeof(g_generated_minimal_capture.data)) {
        g_generated_minimal_capture.length = 0u;
        return MB_SEND_FAILED;
    }
    memcpy(g_generated_minimal_capture.data, data, length);
    g_generated_minimal_capture.length = length;
    return MB_SEND_OK;
}
