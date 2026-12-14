#ifndef YAMBEX_TEST_USER_FIELD_TYPES_H
#define YAMBEX_TEST_USER_FIELD_TYPES_H
#include <stdint.h>
#include <string.h>
typedef struct { uint16_t value, status, unit; } DeviceMeasurement;
/* Native object: 6 bytes. Wire: 8 or 10 bytes, with an encoded value and padding. */
static inline int8_t measurementToWire(void* storage, uint16_t words)
{
    DeviceMeasurement v;
    uint8_t* b = (uint8_t*)storage;
    if (!storage || (words != 4 && words != 5)) return -1;
    memcpy(&v, storage, sizeof(v));
    uint16_t encoded = (uint16_t)(v.value + 1);
    b[0] = (uint8_t)(encoded >> 8); b[1] = (uint8_t)encoded;
    b[2] = (uint8_t)(v.status >> 8); b[3] = (uint8_t)v.status;
    b[4] = (uint8_t)(v.unit >> 8); b[5] = (uint8_t)v.unit;
    b[6] = 0xA5; b[7] = 0x5A;
    if (words == 5) { b[8] = 0x12; b[9] = 0x34; }
    return 0;
}
static inline int8_t measurementFromWire(void* storage, uint16_t words)
{
    DeviceMeasurement v;
    const uint8_t* b = (const uint8_t*)storage;
    if (!storage || (words != 4 && words != 5) || b[6] != 0xA5 || b[7] != 0x5A) return -1;
    v.value = (uint16_t)((((uint16_t)b[0] << 8) | b[1]) - 1);
    v.status = (uint16_t)(((uint16_t)b[2] << 8) | b[3]);
    v.unit = (uint16_t)(((uint16_t)b[4] << 8) | b[5]);
    memcpy(storage, &v, sizeof(v));
    return 0;
}
/* Two wire types can intentionally share the same native C type. */
#define YAMBEX_USER_TYPES(X) \
    X(MEASUREMENT, 0x80u, DeviceMeasurement, measurement, 4u, measurementToWire, measurementFromWire) \
    X(MEASUREMENT_V2, 0x81u, DeviceMeasurement, measurement_v2, 5u, measurementToWire, measurementFromWire)
#endif
