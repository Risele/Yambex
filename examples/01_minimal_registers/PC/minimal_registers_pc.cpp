/*
 * First Yambex example for PC.
 *
 * Build manually:
 *   mkdir -p build
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/yambex.c -o build/yambex.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_frame.c -o build/mb_frame.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_map.c -o build/mb_map.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_register_pipeline.c -o build/mb_register_pipeline.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_access.c -o build/mb_access.o
 *   gcc -Wall -Wextra -std=c11 -Iexamples/01_minimal_registers/PC -Isrc \
 *       -c examples/01_minimal_registers/PC/pc_example_transport.c \
 *       -o build/pc_example_transport_01.o
 *   g++ -Wall -Wextra -std=c++11 -Iexamples/01_minimal_registers/PC -Isrc \
 *       examples/01_minimal_registers/PC/minimal_registers_pc.cpp \
 *       build/yambex.o build/mb_frame.o build/mb_map.o build/mb_bit_pipeline.o \
 *       build/mb_register_pipeline.o build/mb_access.o build/pc_example_transport_01.o \
 *       -o build/01_minimal_registers_pc
 *
 * Run:
 *   build/01_minimal_registers_pc
 */

#include <stdint.h>
#include <stdio.h>

#include "yambex.h"
#define YAMBEX_PC_LOG_IMPLEMENTATION
#include "yambex/pc_log.h"
#include "pc_example_transport.h"

enum {
    REG_TEMPERATURE_TENTHS_C = 0u,
    REG_TEMPERATURE_FLOAT_C = 1u
};

static uint16_t g_temperature_tenths_c = 235u;
static float g_temperature_c = 23.5f;
static uint8_t g_tx[96];
static PcExampleCapture g_response;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(REG_TEMPERATURE_TENTHS_C, 1u, MB_TYPE_UINT16, &g_temperature_tenths_c),
    HREG(REG_TEMPERATURE_FLOAT_C, 2u, MB_TYPE_FLOAT, &g_temperature_c),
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
    uint8_t frame[16];
    uint16_t length;

    mbInit(&mb, 1u, g_tx, (uint16_t)sizeof(g_tx), capture_send, NULL, NULL);

    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    if (mbBuildAndBindMap(&mb, &g_map, &refs) != 0) {
        printf("map build failed\n");
        return 1;
    }

    printf("Yambex 01_minimal_registers PC\n");
    printf("temperature_tenths_c=%u, temperature_c=%.1f\n",
           (unsigned)g_temperature_tenths_c,
           (double)g_temperature_c);

    length = pcExampleMakeReadHolding(1u, 0u, 3u, frame);
    run_request(&mb, "response: ", frame, length);

    length = pcExampleMakeWriteSingleRegister(1u, REG_TEMPERATURE_TENTHS_C, 250u, frame);
    run_request(&mb, "response: ", frame, length);

    length = pcExampleMakeReadHolding(1u, 0u, 1u, frame);
    run_request(&mb, "response: ", frame, length);

    printf("temperature_tenths_c=%u\n", (unsigned)g_temperature_tenths_c);
    return (g_temperature_tenths_c == 250u) ? 0 : 1;
}
