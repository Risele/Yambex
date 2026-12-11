#ifndef YAMBEX_EXAMPLE_USER_TYPES_H
#define YAMBEX_EXAMPLE_USER_TYPES_H

#include <stdint.h>

/* This header is included before yambex_config.h, so it can raise the default
 * staging capacity for the largest application type below.
 */
#ifndef MB_LONGEST_TYPE_BYTES
#define MB_LONGEST_TYPE_BYTES 16u
#endif

#if defined(_MSC_VER)
#define YAMBEX_EXAMPLE_PACKED_BEGIN __pragma(pack(push, 1))
#define YAMBEX_EXAMPLE_PACKED_END   __pragma(pack(pop))
#define YAMBEX_EXAMPLE_PACKED
#elif defined(__GNUC__) || defined(__clang__)
#define YAMBEX_EXAMPLE_PACKED_BEGIN
#define YAMBEX_EXAMPLE_PACKED_END
#define YAMBEX_EXAMPLE_PACKED __attribute__((packed))
#else
#define YAMBEX_EXAMPLE_PACKED_BEGIN
#define YAMBEX_EXAMPLE_PACKED_END
#define YAMBEX_EXAMPLE_PACKED
#endif

YAMBEX_EXAMPLE_PACKED_BEGIN
typedef struct YAMBEX_EXAMPLE_PACKED {
    uint16_t sensor_id;
    float temperature_c;
    float humidity_percent;
    uint32_t pulse_count;
} SensorChannel;

typedef struct YAMBEX_EXAMPLE_PACKED {
    float inlet_pressure_bar;
    float outlet_pressure_bar;
    float bypass_pressure_bar;
} PressureTriple;

typedef struct YAMBEX_EXAMPLE_PACKED {
    float flow_rate_lpm;
    uint8_t alarm_code;
    uint8_t reserved;
    float target_flow_lpm;
} FlowAlarmTarget;
YAMBEX_EXAMPLE_PACKED_END

#if defined(__cplusplus)
static_assert(sizeof(SensorChannel) == 14u, "SensorChannel layout changed");
static_assert(sizeof(PressureTriple) == 12u, "PressureTriple layout changed");
static_assert(sizeof(FlowAlarmTarget) == 10u, "FlowAlarmTarget layout changed");
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
_Static_assert(sizeof(SensorChannel) == 14u, "SensorChannel layout changed");
_Static_assert(sizeof(PressureTriple) == 12u, "PressureTriple layout changed");
_Static_assert(sizeof(FlowAlarmTarget) == 10u, "FlowAlarmTarget layout changed");
#endif

enum {
    MB_EXAMPLE_SENSOR_CHANNEL_WORDS = 7u,
    MB_EXAMPLE_PRESSURE_TRIPLE_WORDS = 6u,
    MB_EXAMPLE_FLOW_ALARM_TARGET_WORDS = 5u
};

static inline void yambexExampleReverseBytes(uint8_t* bytes, uint16_t count)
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

static inline int8_t yambexExampleSensorChannelCodec(void* storage, uint16_t words)
{
    uint8_t* bytes = (uint8_t*)storage;

    if (!bytes || words != (uint16_t)MB_EXAMPLE_SENSOR_CHANNEL_WORDS) {
        return -1;
    }
#if !defined(MB_EXPECT_BIG_ENDIAN)
    yambexExampleReverseBytes(bytes, 2u);
    yambexExampleReverseBytes(bytes + 2u, 4u);
    yambexExampleReverseBytes(bytes + 6u, 4u);
    yambexExampleReverseBytes(bytes + 10u, 4u);
#endif
    return 0;
}

static inline int8_t yambexExamplePressureTripleCodec(void* storage, uint16_t words)
{
    uint8_t* bytes = (uint8_t*)storage;

    if (!bytes || words != (uint16_t)MB_EXAMPLE_PRESSURE_TRIPLE_WORDS) {
        return -1;
    }
#if !defined(MB_EXPECT_BIG_ENDIAN)
    yambexExampleReverseBytes(bytes, 4u);
    yambexExampleReverseBytes(bytes + 4u, 4u);
    yambexExampleReverseBytes(bytes + 8u, 4u);
#endif
    return 0;
}

static inline int8_t yambexExampleFlowAlarmTargetCodec(void* storage, uint16_t words)
{
    uint8_t* bytes = (uint8_t*)storage;

    if (!bytes || words != (uint16_t)MB_EXAMPLE_FLOW_ALARM_TARGET_WORDS) {
        return -1;
    }
#if !defined(MB_EXPECT_BIG_ENDIAN)
    yambexExampleReverseBytes(bytes, 4u);
    yambexExampleReverseBytes(bytes + 6u, 4u);
#endif
    return 0;
}

/*
 * One row describes everything the library needs for one application type:
 * symbol, numeric ID, native C type, MbValue member, Modbus width,
 * native-to-wire codec, and wire-to-native codec.
 */
#define YAMBEX_USER_TYPES(X) \
    X(EXAMPLE_SENSOR_CHANNEL, 0x80u, SensorChannel, sensor_channel, \
      MB_EXAMPLE_SENSOR_CHANNEL_WORDS, \
      yambexExampleSensorChannelCodec, yambexExampleSensorChannelCodec) \
    X(EXAMPLE_PRESSURE_TRIPLE, 0x81u, PressureTriple, pressure_triple, \
      MB_EXAMPLE_PRESSURE_TRIPLE_WORDS, \
      yambexExamplePressureTripleCodec, yambexExamplePressureTripleCodec) \
    X(EXAMPLE_FLOW_ALARM_TARGET, 0x82u, FlowAlarmTarget, flow_alarm_target, \
      MB_EXAMPLE_FLOW_ALARM_TARGET_WORDS, \
      yambexExampleFlowAlarmTargetCodec, yambexExampleFlowAlarmTargetCodec)

#endif /* YAMBEX_EXAMPLE_USER_TYPES_H */
