/* Generated from Yambex schema 1; output format 2. Do not edit manually. */
#include "generated_minimal_maps.h"
#include "application.h"

MbTableMap g_generated_minimal_map;

static MB_TABLE_PRE MbHoldingRegItem g_generated_minimal_map_holding[] MB_TABLE_POST = {
    HREG(0, 1, MB_TYPE_UINT16, &g_generated_temperature_tenths),
    HREG_F(1, 2, MB_TYPE_FLOAT, &g_generated_temperature_float, 1u),
};

int8_t generatedMinimalBuildMaps(void)
{
    {
        MbTableRefs refs = mbTableRefsInit();
        mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_generated_minimal_map_holding), NULL, 0u, NULL, 0u);
        mbTableRefsSetInputRegs(&refs, NULL, 0u, NULL, 0u);
        mbTableRefsSetCoils(&refs, NULL, 0u, NULL, 0u, NULL, 0u);
        mbTableRefsSetDiscreteInputs(&refs, NULL, 0u, NULL, 0u);
        if (mbBuildMap(&g_generated_minimal_map, &refs) != 0) {
            return -1;
        }
    }
    return 0;
}
