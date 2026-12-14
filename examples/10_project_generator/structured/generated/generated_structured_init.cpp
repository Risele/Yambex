/* Generated from Yambex schema 1; output format 2. Do not edit manually. */
#include "generated_structured_init.h"
#include "application.h"

MbBase g_generated_structured_mb;
static uint8_t g_generated_structured_output[128u];

int8_t generatedStructuredInit(void)
{
    if (generatedStructuredBuildMaps() != 0) {
        return -1;
    }
    if (mbInit(&g_generated_structured_mb, 1u,
               g_generated_structured_output, (uint16_t)sizeof(g_generated_structured_output),
               generatedStructuredSend, NULL,
               &g_generated_plant) != 0) {
        return -1;
    }
    mbBindMap(&g_generated_structured_mb, &g_generated_sensor_map);
    return 0;
}
