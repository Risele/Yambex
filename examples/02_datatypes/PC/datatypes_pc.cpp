/*
 * Yambex 02_datatypes for PC.
 *
 * This example selects yambex_user_types.h through YAMBEX_USER_TYPES_HEADER.
 * The same definition must be used while building each C source file in `src/`.
 */

#include <stdint.h>
#include <stdio.h>

#include "yambex.h"
#define YAMBEX_PC_LOG_IMPLEMENTATION
#include "yambex/pc_log.h"
#include "pc_example_transport.h"

enum {
    REG_MODE = 0u,
    REG_PRESSURE_KPA = 1u,
    REG_PULSE_COUNT = 2u,
    REG_TEMPERATURE_C = 4u,
    REG_DEVICE_NAME = 6u,
    REG_PRESSURE_TRIPLE = 20u
};

static uint8_t g_mode = 2u;
static uint16_t g_pressure_kpa = 1013u;
static uint32_t g_pulse_count = 0x01020304u;
static float g_temperature_c = 24.5f;
static char g_device_name[9] = "PUMP-01";
static PressureTriple g_pressures = {
    1.25f,
    1.10f,
    0.15f
};

static uint8_t g_tx[128];
static PcExampleCapture g_response;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(REG_MODE, 1u, MB_TYPE_UINT8, &g_mode),
    HREG(REG_PRESSURE_KPA, 1u, MB_TYPE_UINT16, &g_pressure_kpa),
    HREG_F(REG_PULSE_COUNT, 2u, MB_TYPE_UINT32, &g_pulse_count, 1u),
    HREG_F(REG_TEMPERATURE_C, 2u, MB_TYPE_FLOAT, &g_temperature_c, 1u),
    HREG_F(REG_DEVICE_NAME, 4u, MB_TYPE_STRING, g_device_name, 1u),
    HREG_F(REG_PRESSURE_TRIPLE,
           (uint16_t)MB_EXAMPLE_PRESSURE_TRIPLE_WORDS,
           MB_TYPE_EXAMPLE_PRESSURE_TRIPLE,
           &g_pressures,
           1u),
};

static MbTableMap g_map;

static MbSendStatus capture_send(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    pcExampleCaptureStore(&g_response, data, length);
    return MB_SEND_OK;
}

static void run_request(MbBase* mb, const char* label, uint8_t* frame, uint16_t length)
{
    pcExampleDumpRawFrame("request:  ", frame, length);
    pcExampleRunRequest(mb, frame, length, &g_response);
    pcExampleDumpFrame(label, &g_response);
}

int main(void)
{
    MbBase mb;
    MbTableRefs refs = mbTableRefsInit();
    uint8_t frame[32];
    const uint8_t pressure_payload[12] = {
        0x40u, 0x20u, 0x00u, 0x00u, /* 2.50f */
        0x40u, 0x00u, 0x00u, 0x00u, /* 2.00f */
        0x3Fu, 0x00u, 0x00u, 0x00u  /* 0.50f */
    };
    uint16_t length;

    mbInit(&mb, 1u, g_tx, (uint16_t)sizeof(g_tx), capture_send, NULL, NULL);

    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    if (mbBuildAndBindMap(&mb, &g_map, &refs) != 0) {
        printf("map build failed\n");
        return 1;
    }

    printf("Yambex 02_datatypes PC\n");
    printf("mode=%u pressure=%u pulse=0x%08lX temperature=%.1f name=%s\n",
           (unsigned)g_mode,
           (unsigned)g_pressure_kpa,
           (unsigned long)g_pulse_count,
           (double)g_temperature_c,
           g_device_name);
    printf("pressure triple: %.2f %.2f %.2f\n",
           (double)g_pressures.inlet_pressure_bar,
           (double)g_pressures.outlet_pressure_bar,
           (double)g_pressures.bypass_pressure_bar);

    length = pcExampleMakeReadHolding(1u, 0u, 10u, frame);
    run_request(&mb, "built-in response: ", frame, length);

    length = pcExampleMakeReadHolding(1u,
                                      REG_PRESSURE_TRIPLE,
                                      (uint16_t)MB_EXAMPLE_PRESSURE_TRIPLE_WORDS,
                                      frame);
    run_request(&mb, "struct response:   ", frame, length);

    length = pcExampleMakeWriteMultipleRegisters(1u,
                                                 REG_PRESSURE_TRIPLE,
                                                 (uint16_t)MB_EXAMPLE_PRESSURE_TRIPLE_WORDS,
                                                 pressure_payload,
                                                 frame);
    run_request(&mb, "struct write:      ", frame, length);

    length = pcExampleMakeWriteSingleRegister(1u, REG_PRESSURE_KPA, 1200u, frame);
    run_request(&mb, "write response:    ", frame, length);

    printf("pressure after write=%u\n", (unsigned)g_pressure_kpa);
    printf("pressure triple after write: %.2f %.2f %.2f\n",
           (double)g_pressures.inlet_pressure_bar,
           (double)g_pressures.outlet_pressure_bar,
           (double)g_pressures.bypass_pressure_bar);
    return (g_pressure_kpa == 1200u &&
            g_pressures.inlet_pressure_bar > 2.49f &&
            g_pressures.inlet_pressure_bar < 2.51f &&
            g_pressures.outlet_pressure_bar > 1.99f &&
            g_pressures.outlet_pressure_bar < 2.01f &&
            g_pressures.bypass_pressure_bar > 0.49f &&
            g_pressures.bypass_pressure_bar < 0.51f) ? 0 : 1;
}
