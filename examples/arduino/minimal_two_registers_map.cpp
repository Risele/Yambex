#include "minimal_two_registers_map.h"

enum {
    REG_COUNTER = 0u,
    REG_TEMPERATURE = 1u
};

static ArduinoMinimalState g_state = {
    1234u,
    23.5f
};

static MbTableMap g_reg_map;

static MB_TABLE_PRE MbHoldingRegItem g_regs[] MB_TABLE_POST = {
    HREG(REG_COUNTER, 1, MB_TYPE_UINT16, &g_state.counter),
    HREG(REG_TEMPERATURE, 2, MB_TYPE_FLOAT, &g_state.temperature_c),
};

ArduinoMinimalState* arduino_minimal_get_state(void)
{
    return &g_state;
}

void arduino_minimal_bind_map(MbBase* mb)
{
    MbTableRefs refs = mbTableRefsInit();

    if (!mb) {
        return;
    }

    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_regs), NULL, 0u, NULL, 0u);
    (void)mbBuildAndBindMap(mb, &g_reg_map, &refs);
}
