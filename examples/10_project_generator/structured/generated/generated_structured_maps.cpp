/* Generated from Yambex schema 1; output format 2. Do not edit manually. */
#include "generated_structured_maps.h"
#include "application.h"

MbTableMap g_generated_sensor_map;

static MB_TABLE_PRE MbHoldingRegItem g_generated_sensor_map_holding[] MB_TABLE_POST = {
    HREG(300, 21, MB_TYPE_GENERATED_SENSOR_CHANNEL, NULL, generatedReadSensorChannel, generatedWriteSensorChannel),
};

int8_t generatedStructuredBuildMaps(void)
{
    {
        MbTableRefs refs = mbTableRefsInit();
        mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_generated_sensor_map_holding), NULL, 0u, NULL, 0u);
        mbTableRefsSetInputRegs(&refs, NULL, 0u, NULL, 0u);
        mbTableRefsSetCoils(&refs, NULL, 0u, NULL, 0u, NULL, 0u);
        mbTableRefsSetDiscreteInputs(&refs, NULL, 0u, NULL, 0u);
        if (mbBuildMap(&g_generated_sensor_map, &refs) != 0) {
            return -1;
        }
    }
    return 0;
}
