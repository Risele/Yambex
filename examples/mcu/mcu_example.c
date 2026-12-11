/*
 * mcu_example.c
 *
 * Standalone MCU-oriented integration example for the Modbus RTU slave core.
 *
 * This file is intentionally not part of the default Makefile build. It exists
 * as a minimal reference for firmware integration:
 *   - MbBase initialization
 *   - table-driven dispatch through MbTableMap
 *   - shared user context
 *   - frame processing entry
 *   - send hook usage
 */

#include "yambex.h"
#include <string.h>

#define EXAMPLE_REG_COUNT 4u
#define EXAMPLE_COIL_COUNT 8u
#define EXAMPLE_ACCESS_STR_WORDS 2u

enum {
    EXAMPLE_REG_OPERATOR_ACCESS_CODE = EXAMPLE_REG_COUNT
};

typedef struct {
    uint16_t sensor_thresholds[EXAMPLE_REG_COUNT];
    uint8_t output_relay_mask[(EXAMPLE_COIL_COUNT + 7u) / 8u];
    char operator_access_code[EXAMPLE_ACCESS_STR_WORDS * 2u + 1u];
} ExampleAppContext;

extern void ExamplePlatform_SendBytes(const uint8_t* data, uint16_t length);

static uint8_t g_example_tx_buffer[256];

static int readSensorThreshold(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    ExampleAppContext* app = (ExampleAppContext*)ctx;
    uint16_t index = (uint16_t)(base_addr + offset);

    if (!app || !out || index >= EXAMPLE_REG_COUNT || words != 1u) {
        return -1;
    }

    out->u16 = app->sensor_thresholds[index];
    return 0;
}

static int writeSensorThreshold(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    ExampleAppContext* app = (ExampleAppContext*)ctx;
    uint16_t index = (uint16_t)(base_addr + offset);

    if (!app || !in || index >= EXAMPLE_REG_COUNT || words != 1u) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    app->sensor_thresholds[index] = in->u16;
    return 0;
}

static int readOperatorAccessCode(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    ExampleAppContext* app = (ExampleAppContext*)ctx;

    if (!app || !out || base_addr != EXAMPLE_REG_OPERATOR_ACCESS_CODE || offset != 0u || words != EXAMPLE_ACCESS_STR_WORDS) {
        return -1;
    }

    memcpy(out->str, app->operator_access_code, EXAMPLE_ACCESS_STR_WORDS * 2u);
    return 0;
}

static int writeOperatorAccessCode(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    ExampleAppContext* app = (ExampleAppContext*)ctx;

    if (!app || !in || base_addr != EXAMPLE_REG_OPERATOR_ACCESS_CODE || offset != 0u || words != EXAMPLE_ACCESS_STR_WORDS) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    memcpy(app->operator_access_code, in->str, EXAMPLE_ACCESS_STR_WORDS * 2u);
    app->operator_access_code[sizeof(app->operator_access_code) - 1u] = '\0';
    return 0;
}

static int readOutputRelayMask(uint16_t base_addr, uint16_t offset, MbBitValue* out, uint16_t bit_count, void* ctx)
{
    ExampleAppContext* app = (ExampleAppContext*)ctx;

    if (!app || !out || base_addr != 0u || offset != 0u || bit_count != EXAMPLE_COIL_COUNT) {
        return -1;
    }

    out->u8 = app->output_relay_mask[0];
    return 0;
}

static int writeOutputRelayMask(uint16_t base_addr, uint16_t offset, const MbBitValue* in, uint16_t bit_count, uint8_t is_validation_pass, void* ctx)
{
    ExampleAppContext* app = (ExampleAppContext*)ctx;

    if (!app || !in || base_addr != 0u || offset != 0u || bit_count != EXAMPLE_COIL_COUNT) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }

    app->output_relay_mask[0] = in->u8;
    return 0;
}

static MbSendStatus example_send(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    ExamplePlatform_SendBytes(data, length);
    return MB_SEND_OK;
}

static MB_TABLE_PRE MbCoilItem g_example_coils[] MB_TABLE_POST = {
    COIL(0u, EXAMPLE_COIL_COUNT, MB_BIT_TYPE_BITFIELD8, NULL, readOutputRelayMask, writeOutputRelayMask),
};

static MB_TABLE_PRE MbHoldingRegItem g_example_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, NULL, readSensorThreshold, writeSensorThreshold),
    HREG(1u, 1u, MB_TYPE_UINT16, NULL, readSensorThreshold, writeSensorThreshold),
    HREG(2u, 1u, MB_TYPE_UINT16, NULL, readSensorThreshold, writeSensorThreshold),
    HREG(3u, 1u, MB_TYPE_UINT16, NULL, readSensorThreshold, writeSensorThreshold),
    HREG_F(EXAMPLE_REG_OPERATOR_ACCESS_CODE, EXAMPLE_ACCESS_STR_WORDS, MB_TYPE_STRING, NULL, readOperatorAccessCode, writeOperatorAccessCode, 1),
};
static MbTableMap g_example_map;

void ExampleModbus_Init(MbBase* mb, uint8_t slave_address, ExampleAppContext* app)
{
    MbTableRefs refs = mbTableRefsInit();

    if (!mb || !app) {
        return;
    }

    mbInit(mb,
           slave_address,
           g_example_tx_buffer,
           (uint16_t)sizeof(g_example_tx_buffer),
           example_send,
           NULL, app);

    mbTableRefsSetCoils(&refs, MB_TABLE_ARRAY(g_example_coils), NULL, 0u, NULL, 0u);
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_example_holdings), NULL, 0u, NULL, 0u);

    if (mbBuildAndBindMap(mb, &g_example_map, &refs) != 0) {
        return;
    }
}

void ExampleModbus_OnFrame(MbBase* mb, uint8_t* frame, uint16_t length)
{
    if (!mb || !frame || length == 0u) {
        return;
    }

    mbProcessFrame(mb, frame, length);
}
