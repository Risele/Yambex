/*
 * Minimal PC-side example/test with all register datatypes.
 *
 * This example keeps everything in one translation unit so it can be built as
 * a standalone smoke test. Build the core as C, then link with the C++ example:
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/yambex.c -o build/yambex.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_frame.c -o build/mb_frame.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_map.c -o build/mb_map.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_register_pipeline.c -o build/mb_register_pipeline.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -c src/mb_access.c -o build/mb_access.o
 *   gcc -Wall -Wextra -std=c11 -Isrc -Iexamples/pc -c examples/pc/pc_master_side.c -o build/pc_master_side.o
 *   g++ -Wall -Wextra -std=c++11 -Isrc -Iexamples/pc examples/pc/minimal_datatypes_pc.cpp build/yambex.o build/mb_frame.o build/mb_map.o build/mb_bit_pipeline.o build/mb_register_pipeline.o build/mb_access.o build/pc_master_side.o -o build/minimal_datatypes_pc
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "yambex.h"
#define YAMBEX_PC_LOG_IMPLEMENTATION
#include "yambex/pc_log.h"
#include "pc_master_side.h"

enum {
    REG_U8_DIRECT = 0u,
    REG_U8_CB = 1u,
    REG_U16_DIRECT = 2u,
    REG_U16_CB = 3u,
    REG_U32_DIRECT = 4u,
    REG_U32_CB = 6u,
    REG_U64_DIRECT = 8u,
    REG_U64_CB = 12u,
    REG_I8_DIRECT = 16u,
    REG_I8_CB = 17u,
    REG_I16_DIRECT = 18u,
    REG_I16_CB = 19u,
    REG_I32_DIRECT = 20u,
    REG_I32_CB = 22u,
    REG_I64_DIRECT = 24u,
    REG_I64_CB = 28u,
    REG_FLOAT_DIRECT = 32u,
    REG_FLOAT_CB = 34u,
    REG_STRING_DIRECT = 36u,
    REG_STRING_CB = 40u,
    REG_ACCESS_ASCII = 44u
};

typedef struct {
    uint8_t direct_u8;
    uint8_t pump_duty_percent;
    uint16_t direct_u16;
    uint16_t pressure_limit_kpa;
    uint32_t direct_u32;
    uint32_t pulse_counter;
    uint64_t direct_u64;
    uint64_t energy_counter_wh;
    int8_t direct_i8;
    int8_t trim_offset_steps;
    int16_t direct_i16;
    int16_t room_temp_centi;
    int32_t direct_i32;
    int32_t motor_position_steps;
    int64_t direct_i64;
    int64_t balance_micro_units;
    float direct_float;
    float outlet_temperature;
    char direct_string[9];
    char device_label[9];
    char access_code_text[5];
    char pending_access_code_text[5];
    MbAccessLevel pending_read_level;
    MbAccessLevel pending_write_level;
} PcExampleState;

static PcExampleState g_pc_state = {
    11u,
    12u,
    0x1234u,
    0x2345u,
    0x11223344u,
    0x55667788u,
    0x0102030405060708ull,
    0x1112131415161718ull,
    -5,
    -6,
    -1234,
    -2345,
    -1234567,
    -7654321,
    -1234567890ll,
    -987654321ll,
    12.5f,
    -3.25f,
    "DIR-STR",
    "CB-STR",
    "0",
    "0",
    0u,
    0u
};

static MbBase* g_pc_access_mb = NULL;
static uint8_t g_pc_output_buffer[256];
static PcMasterCapture g_pc_last_tx;

static int pc_example_decode_access_symbol(char symbol, MbAccessLevel* out_level)
{
    unsigned value = 0u;

    if (!out_level) {
        return -1;
    }

    if (symbol >= '0' && symbol <= '9') {
        value = (unsigned)(symbol - '0');
    } else if (symbol >= 'A' && symbol <= 'Z') {
        value = 10u + (unsigned)(symbol - 'A');
    } else if (symbol >= 'a' && symbol <= 'z') {
        value = 10u + (unsigned)(symbol - 'a');
    } else {
        return -1;
    }

    if (value > (unsigned)MB_ACCESS_LEVEL_MAX) {
        return -1;
    }

    *out_level = (MbAccessLevel)value;
    return 0;
}

static int pc_example_parse_access_ascii(const char* ascii,
                                         MbAccessLevel* out_read_level,
                                         MbAccessLevel* out_write_level)
{
    MbAccessLevel read_level = 0u;
    MbAccessLevel write_level = 0u;

    if (!ascii || !out_read_level || !out_write_level) {
        return -1;
    }

    if (pc_example_decode_access_symbol(ascii[0], &read_level) != 0) {
        return -1;
    }

    if (ascii[1] == '\0') {
        write_level = read_level;
    } else {
        if (pc_example_decode_access_symbol(ascii[1], &write_level) != 0) {
            return -1;
        }
    }

    *out_read_level = read_level;
    *out_write_level = write_level;
    return 0;
}

static int readPumpDutyPercent(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !out) {
        return -1;
    }
    out->u8 = state->pump_duty_percent;
    return 0;
}

static int writePumpDutyPercent(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !in) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    state->pump_duty_percent = in->u8;
    return 0;
}

static int readPressureLimitKpa(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !out) {
        return -1;
    }
    out->u16 = state->pressure_limit_kpa;
    return 0;
}

static int writePressureLimitKpa(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !in) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    state->pressure_limit_kpa = in->u16;
    return 0;
}

static int readPulseCounter(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !out) {
        return -1;
    }
    out->u32 = state->pulse_counter;
    return 0;
}

static int writePulseCounter(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !in) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    state->pulse_counter = in->u32;
    return 0;
}

static int readEnergyCounterWh(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !out) {
        return -1;
    }
    out->u64 = state->energy_counter_wh;
    return 0;
}

static int writeEnergyCounterWh(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !in) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    state->energy_counter_wh = in->u64;
    return 0;
}

static int readTrimOffsetSteps(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !out) {
        return -1;
    }
    out->i8 = state->trim_offset_steps;
    return 0;
}

static int writeTrimOffsetSteps(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !in) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    state->trim_offset_steps = in->i8;
    return 0;
}

static int readRoomTempCenti(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !out) {
        return -1;
    }
    out->i16 = state->room_temp_centi;
    return 0;
}

static int writeRoomTempCenti(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !in) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    state->room_temp_centi = in->i16;
    return 0;
}

static int readMotorPositionSteps(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !out) {
        return -1;
    }
    out->i32 = state->motor_position_steps;
    return 0;
}

static int writeMotorPositionSteps(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !in) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    state->motor_position_steps = in->i32;
    return 0;
}

static int readBalanceMicroUnits(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !out) {
        return -1;
    }
    out->i64 = state->balance_micro_units;
    return 0;
}

static int writeBalanceMicroUnits(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !in) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    state->balance_micro_units = in->i64;
    return 0;
}

static int readOutletTemperature(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !out) {
        return -1;
    }
    out->f32 = state->outlet_temperature;
    return 0;
}

static int writeOutletTemperature(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;
    if (!state || !in) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    state->outlet_temperature = in->f32;
    return 0;
}

static int readDeviceLabel(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;

    if (!state || !out) {
        return -1;
    }

    memcpy(out->str, state->device_label, 8u);
    return 0;
}

static int writeDeviceLabel(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;

    if (!state || !in) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }

    memcpy(state->device_label, in->str, 8u);
    state->device_label[sizeof(state->device_label) - 1u] = '\0';
    return 0;
}

static int readAccessCodeText(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;

    if (!state || !out) {
        return -1;
    }

    memcpy(out->str, state->access_code_text, 4u);
    return 0;
}

static int writeAccessCodeText(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    PcExampleState* state = (PcExampleState*)ctx;
    char candidate[sizeof(state->pending_access_code_text)];
    (void)base_addr;
    (void)offset;
    (void)words;

    if (!state || !in) {
        return -1;
    }

    if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass)) {
        memcpy(candidate, in->str, sizeof(candidate) - 1u);
        candidate[sizeof(candidate) - 1u] = '\0';
        if (candidate[1] == (char)MB_STRING_PAD_CHAR) {
            candidate[1] = '\0';
        }
        if (pc_example_parse_access_ascii(candidate,
                                          &state->pending_read_level,
                                          &state->pending_write_level) != 0) {
            return -1;
        }
        memcpy(state->pending_access_code_text, candidate, sizeof(candidate));
    }

    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }

    memcpy(state->access_code_text,
           state->pending_access_code_text,
           sizeof(state->access_code_text));
    if (g_pc_access_mb) {
        mbSetReadAccessLevel(g_pc_access_mb, state->pending_read_level);
        mbSetWriteAccessLevel(g_pc_access_mb, state->pending_write_level);
    }

    return 0;
}

/*
 * Two items per datatype:
 *   - first: direct value_ptr pointer
 *   - second: getter/setter callback
 * Signal callbacks require access level 1.
 */
MB_TABLE_PRE MbHoldingRegItem g_pc_regs[] MB_TABLE_POST = {
    HREG(REG_U8_DIRECT, 1, MB_TYPE_UINT8, &g_pc_state.direct_u8),
    HREG(REG_U8_CB, 1, MB_TYPE_UINT8, &g_pc_state.pump_duty_percent, readPumpDutyPercent, writePumpDutyPercent),
    HREG(REG_U16_DIRECT, 1, MB_TYPE_UINT16, &g_pc_state.direct_u16),
    HREG(REG_U16_CB, 1, MB_TYPE_UINT16, &g_pc_state.pressure_limit_kpa, readPressureLimitKpa, writePressureLimitKpa),
    HREG_F(REG_U32_DIRECT, 2, MB_TYPE_UINT32, &g_pc_state.direct_u32, 1),
    HREG_F(REG_U32_CB, 2, MB_TYPE_UINT32, &g_pc_state.pulse_counter, readPulseCounter, writePulseCounter, 1),
    HREG_F(REG_U64_DIRECT, 4, MB_TYPE_UINT64, &g_pc_state.direct_u64, 1),
    HREG_F(REG_U64_CB, 4, MB_TYPE_UINT64, &g_pc_state.energy_counter_wh, readEnergyCounterWh, writeEnergyCounterWh, 1),
    HREG(REG_I8_DIRECT, 1, MB_TYPE_INT8, &g_pc_state.direct_i8),
    HREG(REG_I8_CB, 1, MB_TYPE_INT8, &g_pc_state.trim_offset_steps, readTrimOffsetSteps, writeTrimOffsetSteps),
    HREG(REG_I16_DIRECT, 1, MB_TYPE_INT16, &g_pc_state.direct_i16),
    HREG(REG_I16_CB, 1, MB_TYPE_INT16, &g_pc_state.room_temp_centi, readRoomTempCenti, writeRoomTempCenti),
    HREG_F(REG_I32_DIRECT, 2, MB_TYPE_INT32, &g_pc_state.direct_i32, 1),
    HREG_F(REG_I32_CB, 2, MB_TYPE_INT32, &g_pc_state.motor_position_steps, readMotorPositionSteps, writeMotorPositionSteps, 1),
    HREG_F(REG_I64_DIRECT, 4, MB_TYPE_INT64, &g_pc_state.direct_i64, 1),
    HREG_F(REG_I64_CB, 4, MB_TYPE_INT64, &g_pc_state.balance_micro_units, readBalanceMicroUnits, writeBalanceMicroUnits, 1),
    HREG_F(REG_FLOAT_DIRECT, 2, MB_TYPE_FLOAT, &g_pc_state.direct_float, 1),
    HREG_F(REG_FLOAT_CB, 2, MB_TYPE_FLOAT, &g_pc_state.outlet_temperature, readOutletTemperature, writeOutletTemperature, 1),
    HREG_F(REG_STRING_DIRECT, 4, MB_TYPE_STRING, g_pc_state.direct_string, 1),
    HREG_F(REG_STRING_CB, 4, MB_TYPE_STRING, g_pc_state.device_label, readDeviceLabel, writeDeviceLabel, 1),
    HREG_F(REG_ACCESS_ASCII, 2, MB_TYPE_STRING, g_pc_state.access_code_text, readAccessCodeText, writeAccessCodeText, 1),
};

MB_TABLE_PRE MbRegAccessRule g_pc_reg_access[] MB_TABLE_POST = {
    AREG(1, 1, 1, 1),
    AREG(3, 1, 1, 1),
    AREG(6, 2, 1, 1),
    AREG(12, 4, 1, 1),
    AREG(17, 1, 1, 1),
    AREG(19, 1, 1, 1),
    AREG(22, 2, 1, 1),
    AREG(28, 4, 1, 1),
    AREG(34, 2, 1, 1),
    AREG(40, 4, 1, 1),
};
static MbTableMap g_pc_map;

static MbSendStatus pc_example_send(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    pcMasterCaptureStore(&g_pc_last_tx, data, length);
    return MB_SEND_OK;
}

int main(void)
{
    MbBase mb;
    MbTableRefs refs = mbTableRefsInit();
    uint8_t frame[32];
    uint16_t len;
    static const uint8_t access_one[4] = { '1', 0u, 0u, 0u };
    static const uint8_t direct_string_bytes[8] = { 'P', 'C', '-', 'O', 'K', '-', '1', 0u };

    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_pc_regs), NULL, 0u, NULL, 0u);
    mbTableRefsSetHoldingRegAccess(&refs, g_pc_reg_access);

    mbInit(&mb,
           1u,
           g_pc_output_buffer,
           (uint16_t)sizeof(g_pc_output_buffer),
           pc_example_send,
           NULL, &g_pc_state);
    if (mbBuildAndBindMap(&mb, &g_pc_map, &refs) != 0) {
        printf("Failed to build register map\n");
        return 1;
    }
    mbSetReadAccessLevel(&mb, 0u);
    mbSetWriteAccessLevel(&mb, 0u);
    g_pc_access_mb = &mb;

    printf("PC datatype example with direct + callback items per type\n");
    printf("Read/write access levels start at %u/%u. Signal callbacks require level 1.\n",
           (unsigned)mbGetReadAccessLevel(&mb),
           (unsigned)mbGetWriteAccessLevel(&mb));

    len = pcMasterMakeReadHolding(1u, REG_U16_CB, 1u, frame);
    pcMasterRunRequest(&mb, frame, len, &g_pc_last_tx);
    pcMasterDumpFrame("Read pressure limit before access:    ", &g_pc_last_tx);

    len = pcMasterMakeWriteMultipleRegisters(1u, REG_ACCESS_ASCII, 2u, access_one, frame);
    pcMasterRunRequest(&mb, frame, len, &g_pc_last_tx);
    pcMasterDumpFrame("Write operator access code \"1\":     ", &g_pc_last_tx);

    len = pcMasterMakeReadHolding(1u, REG_U16_CB, 1u, frame);
    pcMasterRunRequest(&mb, frame, len, &g_pc_last_tx);
    pcMasterDumpFrame("Read pressure limit after access:     ", &g_pc_last_tx);

    len = pcMasterMakeWriteMultipleRegisters(1u, REG_STRING_DIRECT, 4u, direct_string_bytes, frame);
    pcMasterRunRequest(&mb, frame, len, &g_pc_last_tx);
    pcMasterDumpFrame("Write direct string register:         ", &g_pc_last_tx);

    printf("Current operator access code: %s\n", g_pc_state.access_code_text);
    printf("Current runtime read/write access: %u/%u\n",
           (unsigned)mbGetReadAccessLevel(&mb),
           (unsigned)mbGetWriteAccessLevel(&mb));
    printf("Direct string value: %s\n", g_pc_state.direct_string);
    printf("Device label value: %s\n", g_pc_state.device_label);

    return 0;
}
