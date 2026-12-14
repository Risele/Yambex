/* Generated from Yambex schema 1; output format 2. Do not edit manually. */
#include "generated_minimal_init.h"
#include "application.h"

MbBase g_generated_minimal_mb;
static uint8_t g_generated_minimal_output[64u];

int8_t generatedMinimalInit(void)
{
    if (generatedMinimalBuildMaps() != 0) {
        return -1;
    }
    if (mbInit(&g_generated_minimal_mb, 1u,
               g_generated_minimal_output, (uint16_t)sizeof(g_generated_minimal_output),
               generatedMinimalSend, NULL,
               NULL) != 0) {
        return -1;
    }
    mbBindMap(&g_generated_minimal_mb, &g_generated_minimal_map);
    return 0;
}
