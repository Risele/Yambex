#ifndef YAMBEX_GENERATED_STRUCTURED_NATIVE_TYPES_H
#define YAMBEX_GENERATED_STRUCTURED_NATIVE_TYPES_H

#include <stdint.h>

#if defined(_MSC_VER)
#pragma pack(push, 1)
typedef struct {
    uint16_t sensor_id;
    float temperature_c;
    float humidity_percent;
    uint32_t pulse_count;
} GeneratedSensorChannel;
#pragma pack(pop)
#elif defined(__GNUC__) || defined(__clang__)
typedef struct __attribute__((packed)) {
    uint16_t sensor_id;
    float temperature_c;
    float humidity_percent;
    uint32_t pulse_count;
} GeneratedSensorChannel;
#else
typedef struct {
    uint16_t sensor_id;
    float temperature_c;
    float humidity_percent;
    uint32_t pulse_count;
} GeneratedSensorChannel;
#endif

static inline void generatedReverseBytes(uint8_t* bytes, uint16_t count)
{
    uint16_t left = 0u;
    uint16_t right;
    if (!bytes || count < 2u) return;
    right = (uint16_t)(count - 1u);
    while (left < right) {
        uint8_t temporary = bytes[left];
        bytes[left] = bytes[right];
        bytes[right] = temporary;
        left++;
        right--;
    }
}

static inline int8_t generatedSensorChannelCodec(void* storage, uint16_t words)
{
    uint8_t* bytes = (uint8_t*)storage;
    if (!bytes || words != 7u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    generatedReverseBytes(bytes, 2u);
    generatedReverseBytes(bytes + 2u, 4u);
    generatedReverseBytes(bytes + 6u, 4u);
    generatedReverseBytes(bytes + 10u, 4u);
#endif
    return 0;
}

#endif
