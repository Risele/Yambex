#ifndef TEST_ARDUINO_MINIMAL_TWO_REGISTERS_MAP_H
#define TEST_ARDUINO_MINIMAL_TWO_REGISTERS_MAP_H

#include "yambex.h"

typedef struct {
    uint16_t counter;
    float temperature_c;
} ArduinoMinimalState;

ArduinoMinimalState* arduino_minimal_get_state(void);
void arduino_minimal_bind_map(MbBase* mb);

#endif
