#ifndef TEST_ARDUINO_MODBUS_MAP_H
#define TEST_ARDUINO_MODBUS_MAP_H

#include "yambex.h"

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
} ArduinoExampleState;

ArduinoExampleState* arduino_example_get_state(void);
void arduino_example_bind_map(MbBase* mb);

#endif
