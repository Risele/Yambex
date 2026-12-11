#ifndef YAMBEX_STRUCT_ARRAY_USER_TYPES_H
#define YAMBEX_STRUCT_ARRAY_USER_TYPES_H

#include <stdint.h>

#ifndef MB_LONGEST_TYPE_BYTES
#define MB_LONGEST_TYPE_BYTES 14u
#endif

#if defined(_MSC_VER)
#pragma pack(push, 1)
typedef struct {
    uint16_t sensor_id;
    float temperature_c;
    float humidity_percent;
    uint32_t pulse_count;
} SensorChannel;
#pragma pack(pop)
#elif defined(__GNUC__) || defined(__clang__)
typedef struct __attribute__((packed)) {
    uint16_t sensor_id;
    float temperature_c;
    float humidity_percent;
    uint32_t pulse_count;
} SensorChannel;
#else
typedef struct {
    uint16_t sensor_id;
    float temperature_c;
    float humidity_percent;
    uint32_t pulse_count;
} SensorChannel;
#endif

enum { MB_EXAMPLE_SENSOR_CHANNEL_WORDS = 7u };

static inline void yambexSensorReverseBytes(uint8_t* bytes, uint16_t count)
{
    uint16_t left = 0u;
    uint16_t right;

    if (!bytes || count < 2u) {
        return;
    }
    right = (uint16_t)(count - 1u);
    while (left < right) {
        uint8_t temporary = bytes[left];
        bytes[left] = bytes[right];
        bytes[right] = temporary;
        left++;
        right--;
    }
}

static inline int8_t yambexSensorChannelCodec(void* storage, uint16_t words)
{
    uint8_t* bytes = (uint8_t*)storage;

    if (!bytes || words != (uint16_t)MB_EXAMPLE_SENSOR_CHANNEL_WORDS) {
        return -1;
    }
#if !defined(MB_EXPECT_BIG_ENDIAN)
    yambexSensorReverseBytes(bytes, 2u);
    yambexSensorReverseBytes(bytes + 2u, 4u);
    yambexSensorReverseBytes(bytes + 6u, 4u);
    yambexSensorReverseBytes(bytes + 10u, 4u);
#endif
    return 0;
}

#define YAMBEX_USER_TYPES(X) \
    X(EXAMPLE_SENSOR_CHANNEL, 0x80u, SensorChannel, sensor_channel, \
      MB_EXAMPLE_SENSOR_CHANNEL_WORDS, \
      yambexSensorChannelCodec, yambexSensorChannelCodec)

#endif /* YAMBEX_STRUCT_ARRAY_USER_TYPES_H */

