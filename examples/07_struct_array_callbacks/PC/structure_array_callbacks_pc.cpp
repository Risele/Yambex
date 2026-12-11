/*
 * PC-side example: mapping an array of structures through callbacks.
 *
 * This example selects yambex_user_types.h through the
 * YAMBEX_USER_TYPES_HEADER build definition.
 *
 * The Modbus map exposes SensorChannel[] as one contiguous Holding-register
 * range. Each callback receives:
 *   base_addr = first Modbus register of the descriptor
 *   offset    = requested register offset from base_addr
 *
 * SensorChannel width is derived with sizeof(), so the callback selects
 * sensors[offset / SENSOR_CHANNEL_WORDS] without hardcoding the descriptor
 * start address. The local data-type header also documents how each mixed
 * field is converted to Modbus byte order.
 *
 * Build:
 *   gcc -Wall -Wextra -std=c11 -Iexamples/07_struct_array_callbacks/PC -Isrc -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h -c src/yambex.c -o build/yambex_07_struct.o
 *   gcc -Wall -Wextra -std=c11 -Iexamples/07_struct_array_callbacks/PC -Isrc -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h -c src/mb_frame.c -o build/mb_frame_07_struct.o
 *   gcc -Wall -Wextra -std=c11 -Iexamples/07_struct_array_callbacks/PC -Isrc -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h -c src/mb_map.c -o build/mb_map_07_struct.o
 *   gcc -Wall -Wextra -std=c11 -Iexamples/07_struct_array_callbacks/PC -Isrc -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline_07_struct.o
 *   gcc -Wall -Wextra -std=c11 -Iexamples/07_struct_array_callbacks/PC -Isrc -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h -c src/mb_register_pipeline.c -o build/mb_register_pipeline_07_struct.o
 *   gcc -Wall -Wextra -std=c11 -Iexamples/07_struct_array_callbacks/PC -Isrc -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h -c src/mb_access.c -o build/mb_access_07_struct.o
 *   gcc -Wall -Wextra -std=c11 -Iexamples/07_struct_array_callbacks/PC -Isrc -c examples/07_struct_array_callbacks/PC/pc_example_transport.c -o build/pc_example_transport_07.o
 *   g++ -Wall -Wextra -std=c++11 -Iexamples/07_struct_array_callbacks/PC -Isrc -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h examples/07_struct_array_callbacks/PC/structure_array_callbacks_pc.cpp build/yambex_07_struct.o build/mb_frame_07_struct.o build/mb_map_07_struct.o build/mb_bit_pipeline_07_struct.o build/mb_register_pipeline_07_struct.o build/mb_access_07_struct.o build/pc_example_transport_07.o -o build/07_struct_array_callbacks_pc
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "yambex.h"
#define YAMBEX_PC_LOG_IMPLEMENTATION
#include "yambex/pc_log.h"
#include "pc_example_transport.h"

enum {
    SENSOR_COUNT = 3u,
    SENSOR_CHANNEL_WORDS = (unsigned)(sizeof(SensorChannel) / sizeof(uint16_t)),
    REG_SENSOR_CHANNELS = 300u
};

typedef struct {
    SensorChannel sensors[SENSOR_COUNT];
} PlantState;

static PlantState g_plant = {
    {
        { 101u, 12.5f, 45.25f, 0x11223344u },
        { 102u, -3.25f, 50.5f, 0x55667788u },
        { 103u, 21.75f, 55.0f, 0x99AABBCCu }
    }
};

static uint16_t g_last_base_addr = 0u;
static uint16_t g_last_offset = 0u;
static uint8_t g_out[128];
static PcExampleCapture g_tx;

static uint16_t sensorIndexFromOffset(uint16_t offset)
{
    return (uint16_t)(offset / (uint16_t)(sizeof(SensorChannel) / sizeof(uint16_t)));
}

static int readSensorChannel(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PlantState* plant = (PlantState*)ctx;
    uint16_t index = sensorIndexFromOffset(offset);

    (void)base_addr;
    (void)words;

    g_last_base_addr = base_addr;
    g_last_offset = offset;
    out->sensor_channel = plant->sensors[index];
    return 0;
}

static int writeSensorChannel(uint16_t base_addr,
                              uint16_t offset,
                              const MbValue* in,
                              uint16_t words,
                              uint8_t is_validation_pass,
                              void* ctx)
{
    PlantState* plant = (PlantState*)ctx;
    SensorChannel next = in->sensor_channel;
    uint16_t index = sensorIndexFromOffset(offset);

    (void)base_addr;
    (void)words;

    if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass) &&
        (next.humidity_percent < 0.0f || next.humidity_percent > 100.0f)) {
        return -1;
    }

    if (MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        plant->sensors[index] = next;
    }

    return 0;
}

MB_TABLE_PRE MbHoldingRegItem g_sensor_regs[] MB_TABLE_POST = {
    HREG(REG_SENSOR_CHANNELS,
         (uint16_t)(SENSOR_COUNT * SENSOR_CHANNEL_WORDS),
         MB_TYPE_EXAMPLE_SENSOR_CHANNEL,
         NULL,
         readSensorChannel,
         writeSensorChannel),
};

static MbTableMap g_map;

static MbSendStatus capture_tx(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    pcExampleCaptureStore(&g_tx, data, length);
    return MB_SEND_OK;
}

int main(void)
{
    MbBase mb;
    MbTableRefs refs = mbTableRefsInit();
    uint8_t frame[32];
    uint16_t len;
    int failed = 0;

    static const uint8_t expected_temp_read[] = {
        1u, MB_FC_READ_HOLDING_REGISTERS, 28u,
        0x00u, 0x65u, 0x41u, 0x48u, 0x00u, 0x00u,
        0x42u, 0x35u, 0x00u, 0x00u, 0x11u, 0x22u, 0x33u, 0x44u,
        0x00u, 0x66u, 0xC0u, 0x50u, 0x00u, 0x00u,
        0x42u, 0x4Au, 0x00u, 0x00u, 0x55u, 0x66u, 0x77u, 0x88u
    };
    static const uint8_t expected_limit_write[] = {
        1u, MB_FC_WRITE_SINGLE_REGISTER, 0x01u, 0x36u, 0x42u, 0x6Eu
    };
    static const uint8_t expected_limit_read[] = {
        1u, MB_FC_READ_HOLDING_REGISTERS, 2u, 0x42u, 0x6Eu
    };

    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_sensor_regs), NULL, 0u, NULL, 0u);
    if (mbBuildMap(&g_map, &refs) != 0) {
        printf("map build failed\n");
        return 1;
    }

    mbInit(&mb, 1u, g_out, (uint16_t)sizeof(g_out), capture_tx, NULL, &g_plant);
    mbBindMap(&mb, &g_map);

    len = pcExampleMakeReadHolding(1u, REG_SENSOR_CHANNELS, (uint16_t)(2u * SENSOR_CHANNEL_WORDS), frame);
    pcExampleRunRequest(&mb, frame, len, &g_tx);
    failed |= (g_tx.length == 0u);
    pcExampleDumpFrame("Read first two mixed sensor channels: ", &g_tx);
    failed |= !pcExampleFrameEquals(&g_tx, expected_temp_read, (uint16_t)sizeof(expected_temp_read));
    failed |= (g_last_base_addr != REG_SENSOR_CHANNELS || g_last_offset != SENSOR_CHANNEL_WORDS);

    len = pcExampleMakeWriteSingleRegister(1u, (uint16_t)(REG_SENSOR_CHANNELS + SENSOR_CHANNEL_WORDS + 3u), 0x426Eu, frame);
    pcExampleRunRequest(&mb, frame, len, &g_tx);
    failed |= (g_tx.length == 0u);
    pcExampleDumpFrame("Write sensor 1 humidity high word: ", &g_tx);
    failed |= !pcExampleFrameEquals(&g_tx, expected_limit_write, (uint16_t)sizeof(expected_limit_write));
    failed |= (g_plant.sensors[1].humidity_percent < 59.49f ||
               g_plant.sensors[1].humidity_percent > 59.51f);

    len = pcExampleMakeReadHolding(1u, (uint16_t)(REG_SENSOR_CHANNELS + SENSOR_CHANNEL_WORDS + 3u), 1u, frame);
    pcExampleRunRequest(&mb, frame, len, &g_tx);
    failed |= (g_tx.length == 0u);
    pcExampleDumpFrame("Read sensor 1 humidity high word: ", &g_tx);
    failed |= !pcExampleFrameEquals(&g_tx, expected_limit_read, (uint16_t)sizeof(expected_limit_read));

    printf("Callback saw base_addr=%u and last offset=%u\n",
           (unsigned)g_last_base_addr,
           (unsigned)g_last_offset);
    printf("%s\n", failed ? "FAIL" : "OK");

    return failed ? 1 : 0;
}
