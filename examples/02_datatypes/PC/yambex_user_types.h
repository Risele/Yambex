#ifndef YAMBEX_DATATYPES_PC_USER_TYPES_H
#define YAMBEX_DATATYPES_PC_USER_TYPES_H

#include <stdint.h>

#ifndef MB_LONGEST_TYPE_BYTES
#define MB_LONGEST_TYPE_BYTES 12u
#endif

#if defined(_MSC_VER)
#pragma pack(push, 1)
typedef struct {
    float inlet_pressure_bar;
    float outlet_pressure_bar;
    float bypass_pressure_bar;
} PressureTriple;
#pragma pack(pop)
#elif defined(__GNUC__) || defined(__clang__)
typedef struct __attribute__((packed)) {
    float inlet_pressure_bar;
    float outlet_pressure_bar;
    float bypass_pressure_bar;
} PressureTriple;
#else
typedef struct {
    float inlet_pressure_bar;
    float outlet_pressure_bar;
    float bypass_pressure_bar;
} PressureTriple;
#endif

enum { MB_EXAMPLE_PRESSURE_TRIPLE_WORDS = 6u };

static inline void yambexPressureReverse4(uint8_t* bytes)
{
    uint8_t temporary = bytes[0];
    bytes[0] = bytes[3];
    bytes[3] = temporary;
    temporary = bytes[1];
    bytes[1] = bytes[2];
    bytes[2] = temporary;
}

static inline int8_t yambexPressureTripleCodec(void* storage, uint16_t words)
{
    uint8_t* bytes = (uint8_t*)storage;

    if (!bytes || words != (uint16_t)MB_EXAMPLE_PRESSURE_TRIPLE_WORDS) {
        return -1;
    }
#if !defined(MB_EXPECT_BIG_ENDIAN)
    yambexPressureReverse4(bytes);
    yambexPressureReverse4(bytes + 4u);
    yambexPressureReverse4(bytes + 8u);
#endif
    return 0;
}

#define YAMBEX_USER_TYPES(X) \
    X(EXAMPLE_PRESSURE_TRIPLE, 0x80u, PressureTriple, pressure_triple, \
      MB_EXAMPLE_PRESSURE_TRIPLE_WORDS, \
      yambexPressureTripleCodec, yambexPressureTripleCodec)

#endif /* YAMBEX_DATATYPES_PC_USER_TYPES_H */
