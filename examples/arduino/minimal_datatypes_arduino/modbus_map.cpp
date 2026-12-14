#include "modbus_map.h"

#include <string.h>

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

static ArduinoExampleState g_state = {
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

static MbBase* g_access_mb = 0;
static MbTableMap g_reg_map;

static int arduino_example_decode_access_symbol(char symbol, MbAccessLevel* out_level)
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

static int arduino_example_parse_access_ascii(const char* ascii,
                                              MbAccessLevel* out_read_level,
                                              MbAccessLevel* out_write_level)
{
    MbAccessLevel read_level = 0u;
    MbAccessLevel write_level = 0u;

    if (!ascii || !out_read_level || !out_write_level) {
        return -1;
    }

    if (arduino_example_decode_access_symbol(ascii[0], &read_level) != 0) {
        return -1;
    }

    if (ascii[1] == '\0') {
        write_level = read_level;
    } else {
        if (arduino_example_decode_access_symbol(ascii[1], &write_level) != 0) {
            return -1;
        }
    }

    *out_read_level = read_level;
    *out_write_level = write_level;
    return 0;
}

static int readPumpDutyPercent(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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

static int readPulseCounter(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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

static int readPressureLimitKpa(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
    (void)base_addr;
    (void)offset;
    (void)words;

    if (!state || !in) {
        return -1;
    }
    if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass) && in->u16 > 1000u) {
        return -1;
    }
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }

    state->pressure_limit_kpa = in->u16;
    return 0;
}

static int readOutletTemperature(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
    float value = 0.0f;

    if (!state || !in || base_addr != REG_FLOAT_CB || offset != 0u || words != 2u) {
        return -1;
    }
    if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass)) {
        value = in->f32;
        if (!(value >= -100.0f && value <= 100.0f)) {
            return -1;
        }
    }

    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }

    state->outlet_temperature = in->f32;
    return 0;
}

static int readDeviceLabel(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;

    if (!state || !in || base_addr != REG_STRING_CB || offset != 0u || words != 4u) {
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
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
    ArduinoExampleState* state = (ArduinoExampleState*)ctx;
    char candidate[sizeof(state->access_code_text)];
    MbAccessLevel read_level = 0u;
    MbAccessLevel write_level = 0u;

    if (!state || !in || base_addr != REG_ACCESS_ASCII || offset != 0u || words != 2u) {
        return -1;
    }
    if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass)) {
        memcpy(candidate, in->str, 4u);
        candidate[sizeof(candidate) - 1u] = '\0';

        if (candidate[1] == (char)MB_STRING_PAD_CHAR) {
            candidate[1] = '\0';
        }

        if (arduino_example_parse_access_ascii(candidate, &read_level, &write_level) != 0) {
            return -1;
        }

        memcpy(state->pending_access_code_text, candidate, sizeof(candidate));
        state->pending_read_level = read_level;
        state->pending_write_level = write_level;
    }

    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }

    memcpy(state->access_code_text,
           state->pending_access_code_text,
           sizeof(state->access_code_text));

    if (g_access_mb) {
        mbSetReadAccessLevel(g_access_mb, state->pending_read_level);
        mbSetWriteAccessLevel(g_access_mb, state->pending_write_level);
    }

    return 0;
}

static MB_TABLE_PRE MbHoldingRegItem g_regs[] MB_TABLE_POST = {
    HREG(REG_U8_DIRECT, 1, MB_TYPE_UINT8, &g_state.direct_u8),
    HREG(REG_U8_CB, 1, MB_TYPE_UINT8, &g_state.pump_duty_percent, readPumpDutyPercent, writePumpDutyPercent),
    HREG(REG_U16_DIRECT, 1, MB_TYPE_UINT16, &g_state.direct_u16),
    HREG(REG_U16_CB, 1, MB_TYPE_UINT16, &g_state.pressure_limit_kpa, readPressureLimitKpa, writePressureLimitKpa),
    HREG_F(REG_U32_DIRECT, 2, MB_TYPE_UINT32, &g_state.direct_u32, 1),
    HREG_F(REG_U32_CB, 2, MB_TYPE_UINT32, &g_state.pulse_counter, readPulseCounter, writePulseCounter, 1),
    HREG_F(REG_U64_DIRECT, 4, MB_TYPE_UINT64, &g_state.direct_u64, 1),
    HREG_F(REG_U64_CB, 4, MB_TYPE_UINT64, &g_state.energy_counter_wh, readEnergyCounterWh, writeEnergyCounterWh, 1),
    HREG(REG_I8_DIRECT, 1, MB_TYPE_INT8, &g_state.direct_i8),
    HREG(REG_I8_CB, 1, MB_TYPE_INT8, &g_state.trim_offset_steps, readTrimOffsetSteps, writeTrimOffsetSteps),
    HREG(REG_I16_DIRECT, 1, MB_TYPE_INT16, &g_state.direct_i16),
    HREG(REG_I16_CB, 1, MB_TYPE_INT16, &g_state.room_temp_centi, readRoomTempCenti, writeRoomTempCenti),
    HREG_F(REG_I32_DIRECT, 2, MB_TYPE_INT32, &g_state.direct_i32, 1),
    HREG_F(REG_I32_CB, 2, MB_TYPE_INT32, &g_state.motor_position_steps, readMotorPositionSteps, writeMotorPositionSteps, 1),
    HREG_F(REG_I64_DIRECT, 4, MB_TYPE_INT64, &g_state.direct_i64, 1),
    HREG_F(REG_I64_CB, 4, MB_TYPE_INT64, &g_state.balance_micro_units, readBalanceMicroUnits, writeBalanceMicroUnits, 1),
    HREG_F(REG_FLOAT_DIRECT, 2, MB_TYPE_FLOAT, &g_state.direct_float, 1),
    HREG_F(REG_FLOAT_CB, 2, MB_TYPE_FLOAT, &g_state.outlet_temperature, readOutletTemperature, writeOutletTemperature, 1),
    HREG_F(REG_STRING_DIRECT, 4, MB_TYPE_STRING, g_state.direct_string, 1),
    HREG_F(REG_STRING_CB, 4, MB_TYPE_STRING, g_state.device_label, readDeviceLabel, writeDeviceLabel, 1),
    HREG_F(REG_ACCESS_ASCII, 2, MB_TYPE_STRING, g_state.access_code_text, readAccessCodeText, writeAccessCodeText, 1),
};

static MB_TABLE_PRE MbRegAccessRule g_reg_access[] MB_TABLE_POST = {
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

ArduinoExampleState* arduino_example_get_state(void)
{
    return &g_state;
}

void arduino_example_bind_map(MbBase* mb)
{
    MbTableRefs refs = mbTableRefsInit();

    if (!mb) {
        return;
    }

    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_regs), NULL, 0u, NULL, 0u);
    mbTableRefsSetHoldingRegAccess(&refs, g_reg_access);
    g_access_mb = mb;
    if (mbBuildAndBindMap(mb, &g_reg_map, &refs) != 0) {
        return;
    }
}
