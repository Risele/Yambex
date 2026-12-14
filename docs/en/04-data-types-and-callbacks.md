# Representing register and bit data

[Русский](../ru/04-data-types-and-callbacks.md)

The type determines how a value is represented in memory and on the wire. Bind a direct pointer to
storage, or use callbacks to compute values and access hardware. The core performs byte conversion.

## Built-in register types

| Type | Registers per element |
| --- | ---: |
| `MB_TYPE_UINT8`, `MB_TYPE_INT8` | 1 |
| `MB_TYPE_UINT16`, `MB_TYPE_INT16` | 1 |
| `MB_TYPE_UINT32`, `MB_TYPE_INT32`, `MB_TYPE_FLOAT` | 2 |
| `MB_TYPE_UINT64`, `MB_TYPE_INT64` | 4 |
| `MB_TYPE_STRING` | Determined by descriptor length. |

An 8-bit value occupies an entire register. `MB_8BIT_IN_HIGH_BYTE` selects its byte position. The core
does not automatically pack two such values into one register. Size `MB_LONGEST_TYPE_BYTES` for the
largest value used.

### Byte order for 32-bit and 64-bit values

Letters identify bytes from most to least significant. For `0x11223344`:

| Suffix | Wire bytes |
| --- | --- |
| `_ABCD` | `11 22 33 44` |
| `_BADC` | `22 11 44 33` |
| `_CDAB` | `33 44 11 22` |
| `_DCBA` | `44 33 22 11` |

These variants are available for `MB_TYPE_UINT32_*`, `MB_TYPE_INT32_*` and `MB_TYPE_FLOAT_*`. For 64-bit
integers, use `_ABCDEFGH`, `_BADCFEHG`, `_GHEFCDAB` or `_HGFEDCBA`. Explicit names have the same meaning
in every configuration:

```c
static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0, 2, MB_TYPE_FLOAT_ABCD, &g_temperature),
    HREG(2, 2, MB_TYPE_FLOAT_CDAB, &g_pressure),
    HREG(4, 2, MB_TYPE_UINT32_DCBA, &g_counter),
};
```

The short names default to `_ABCD` / `_ABCDEFGH`. To select another variant, use the common application
header:

```c
#include <yambex_config.h>
#define MB_TYPE_FLOAT  MB_TYPE_FLOAT_CDAB
#define MB_TYPE_UINT32 MB_TYPE_UINT32_CDAB
```

An alias must stay within the same underlying type category. Do not alias `MB_TYPE_FLOAT` to an integer
type. The selected order applies to pointers, arrays, callbacks and partial operations.
`MB_EXPECT_BIG_ENDIAN` sets CPU byte order separately.

## `MB_TYPE_STRING` strings

A string occupies a fixed window of `len * 2` bytes. Specify its length in registers. It remains
constant across requests. For an actual array, use a macro that checks capacity:

```c
static char g_name[8];

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG_STRING_BUFFER(20, 4, g_name),
};
```

The available forms are `HREG_STRING_BUFFER(addr, words, buffer)`,
`HREG_STRING_BUFFER_F(addr, words, buffer, write_full)` and `IREG_STRING_BUFFER(addr, words, buffer)`.
Supply an array of one-byte elements. The library cannot determine the size of an object behind an
ordinary pointer.

A direct read copies bytes up to the first zero and pads the remainder with `MB_STRING_PAD_CHAR`. A
getter receives a prefilled `MbValue` and supplies the final bytes of the window. A write copies the
received bytes without appending a terminating zero. A partial write preserves the rest of the value. If
C string functions need a terminator, add it within the bounds of the application’s storage.

Example of a computed string:

```c
static char g_label[9] = "RUN";

static int read_label(uint16_t base_addr,
                      uint16_t offset,
                      MbValue* out,
                      uint16_t words,
                      void* ctx)
{
    (void)base_addr;
    (void)offset;
    (void)ctx;

    if (!out || words != 4u) {
        return MB_GETTER_ERROR;
    }

    memcpy(out->str, g_label, 8u);
    return MB_GETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(20, 4, MB_TYPE_STRING, g_label, read_label, NULL),
};
```

The callback can supply different text but cannot change the window size.
`MB_STRING_SWAP_BYTES_IN_WORDS` swaps the two bytes in each word.

## Accessing a value

Bind a named field by putting its address in the map entry. If the value is calculated on read or a
write accesses hardware, use [getters and setters](../CONTEXT_GUIDE_EN.md). The
[write policy](write-policies.md) determines callback order and the field state after a failure.

## Bit values

The size of `MbBitValue` depends on `MB_LONGEST_BIT_TYPE_BYTES`. For `MB_BIT_TYPE_BOOL`, each call
processes one bit through `bit`. For `MB_BIT_TYPE_BITFIELD8/16/32/64`, each call processes one scalar
through `bytes` or the corresponding integer member. Signatures:

```c
int bit_getter(uint16_t base_addr,
               uint16_t offset,
               MbBitValue* out,
               uint16_t bit_count,
               void* ctx);
```


```c
int bit_setter(uint16_t base_addr,
               uint16_t offset,
               const MbBitValue* in,
               uint16_t bit_count,
               uint8_t is_validation_pass,
               void* ctx);
```

`bit_count` is one for `BOOL` and the scalar width for `BITFIELD*`. A partial mask write reads the
original value, preserves unaffected bits and passes the updated scalar to the setter.

## Application-defined types

Create the `yambex_user_types.h` header. The `YAMBEX_USER_TYPES(X)` catalog expands at compile time. It
does not allocate a callback table in RAM. Example for three 32-bit `float` values:

```c
#ifndef MY_DEVICE_YAMBEX_USER_TYPES_H
#define MY_DEVICE_YAMBEX_USER_TYPES_H

#include <stdint.h>

#undef MB_LONGEST_TYPE_BYTES
#define MB_LONGEST_TYPE_BYTES 12u

typedef struct {
    float inlet_bar;
    float outlet_bar;
    float bypass_bar;
} PressureTriple;

#if defined(__cplusplus)
static_assert(sizeof(PressureTriple) == 12u, "unexpected PressureTriple layout");
#else
_Static_assert(sizeof(PressureTriple) == 12u, "unexpected PressureTriple layout");
#endif

static inline void pressureReverseFloatBytes(uint8_t* bytes)
{
    uint8_t temporary = bytes[0];
    bytes[0] = bytes[3];
    bytes[3] = temporary;
    temporary = bytes[1];
    bytes[1] = bytes[2];
    bytes[2] = temporary;
}

/*
 * This permutation is reversible, so one function handles
 * both conversion directions between storage and wire order.
 */
static inline int8_t pressureTripleCodec(void* storage, uint16_t words)
{
    uint8_t* bytes = (uint8_t*)storage;

    if (!bytes || words != 6u) {
        return -1;
    }
#if !defined(MB_EXPECT_BIG_ENDIAN)
    pressureReverseFloatBytes(bytes);
    pressureReverseFloatBytes(bytes + 4u);
    pressureReverseFloatBytes(bytes + 8u);
#endif
    return 0;
}

#define YAMBEX_USER_TYPES(X) \
    X(PRESSURE_TRIPLE, 0x80u, PressureTriple, pressure_triple, 6u, \
      pressureTripleCodec, pressureTripleCodec)

#endif
```

A catalog entry specifies the name, unique `0x80..0xFF` identifier, C type, `MbValue` member name,
register count and two conversion functions. The example generates `MB_TYPE_PRESSURE_TRIPLE` and
`MbValue.pressure_triple`. Six registers occupy 12 bytes on the wire.

A conversion function has this signature:

```c
int8_t codec(void* storage, uint16_t word_count);
```

It returns zero on success. For a reversible permutation, you can use the same function in both
directions. If packing and unpacking differ, supply separate functions. The catalog registers functions.
The application defines how to convert the structure fields. Getters and setters use native memory
representation. Do not swap bytes again inside these callbacks.

The compiler checks identifiers, width and type capacity. Treat a signature mismatch as a build error.
The example assumes a 32-bit `float` with the representation required by the device protocol. `sizeof`
alone does not establish the numeric format. Check alignment, padding and reserved bytes in the
application.

Pass `-Iapplication` and `-DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h` to every module. Increase
`MB_LONGEST_TYPE_BYTES` in the common configuration. Use the same catalog throughout the program.

Choose a positive `words` count. The catalog limit is `MB_MAX_REGS_PER_REQ` in a Slave-only build
and 125 when Master is enabled. The native structure, including padding, must fit in both
`MB_LONGEST_TYPE_BYTES` and `2 * words` bytes. The Slave field-array macros also require
`2 * words <= MB_LONGEST_TYPE_BYTES`. Check the request limit for the intended function and
device separately, since a single typed value must fit in one request. Encode reserved wire bytes
explicitly in the codec.

## Structures and arrays of structures

Use `HREG_FIELD_A(...)` / `IREG_FIELD_A(...)` for the same scalar or registered compound field across a
structure array. The macros generate ordinary descriptors with direct pointers. See the
[register model guide](03-register-model.md#fields-in-an-array-of-structures) for an example and limits.

The following example transfers an entire structure as one application-defined type. You can expose a
single application-defined value through a direct pointer. To expose an array as one range, callbacks
can select an element using `offset`. To generate separate direct descriptors for compound fields
without these callbacks, use `HREG_FIELD_A`. Use `HREG_A*` / `IREG_A*` for scalar arrays.

Example of a seven-register structure:

```c
#pragma pack(push, 1)
typedef struct {
    uint16_t sensor_id;
    float temperature_c;
    float humidity_percent;
    uint32_t pulse_count;
} SensorChannel;
#pragma pack(pop)

enum {
    SENSOR_WORDS = 7u
};

#if defined(__cplusplus)
static_assert(sizeof(SensorChannel) == 14u, "unexpected SensorChannel layout");
#else
_Static_assert(sizeof(SensorChannel) == 14u, "unexpected SensorChannel layout");
#endif
```

This type requires `MB_LONGEST_TYPE_BYTES >= 14u`, a `SENSOR_CHANNEL` catalog entry and conversion
functions. Structure packing depends on the compiler. Here `#pragma pack` specifies the representation
chosen for the example.

Single structure:

```c
static SensorChannel g_sensor;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(300, SENSOR_WORDS, MB_TYPE_SENSOR_CHANNEL, &g_sensor),
};
```


```c
static MB_TABLE_PRE MbInputRegItem g_inputs[] MB_TABLE_POST = {
    IREG(300, SENSOR_WORDS, MB_TYPE_SENSOR_CHANNEL, &g_sensor),
};
```

Array and array window:

```c
static SensorChannel g_sensors[3];

enum {
    SENSOR_COUNT = sizeof(g_sensors) / sizeof(g_sensors[0])
};
```


```c
static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(300,
         SENSOR_COUNT * SENSOR_WORDS,
         MB_TYPE_SENSOR_CHANNEL,
         NULL,
         read_sensor_channel,
         write_sensor_channel),
};
```

The catalog describes one `SensorChannel`. The three element offsets are `0`, `7` and `14`. Their
addresses are `300..306`, `307..313` and `314..320`. The callbacks check bounds and select an element by
`offset / SENSOR_WORDS`:

```c
static int read_sensor_channel(uint16_t base_addr,
                               uint16_t offset,
                               MbValue* out,
                               uint16_t word_count,
                               void* ctx)
{
    SensorChannel* sensors = (SensorChannel*)ctx;
    uint16_t index;

    (void)base_addr;

    if (!sensors || !out || word_count != SENSOR_WORDS ||
        (offset % SENSOR_WORDS) != 0u) {
        return -1;
    }

    index = (uint16_t)(offset / SENSOR_WORDS);
    if (index >= SENSOR_COUNT) {
        return -1;
    }

    out->sensor_channel = sensors[index];
    return 0;
}

static int write_sensor_channel(uint16_t base_addr,
                                uint16_t offset,
                                const MbValue* in,
                                uint16_t word_count,
                                uint8_t is_validation_pass,
                                void* ctx)
{
    SensorChannel* sensors = (SensorChannel*)ctx;
    uint16_t index;

    (void)base_addr;

    if (!sensors || !in || word_count != SENSOR_WORDS ||
        (offset % SENSOR_WORDS) != 0u) {
        return -1;
    }

    index = (uint16_t)(offset / SENSOR_WORDS);
    if (index >= SENSOR_COUNT) {
        return -1;
    }

    if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass) &&
        (in->sensor_channel.humidity_percent < 0.0f ||
         in->sensor_channel.humidity_percent > 100.0f)) {
        return -1;
    }

    if (MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        sensors[index] = in->sensor_channel;
    }
    return 0;
}
```

For a single-register read, the core still obtains and converts the complete structure, then copies only
the requested word to the reply. A partial write first reads the structure, converts it to wire bytes,
replaces the requested words and converts it back. The setter receives the complete updated element.
Partial writes therefore need a readable pointer or a getter. `write_full` can prohibit a partial write.

For buildable examples, see [single structure](../../examples/02_datatypes/README.en.md) and
[array of structures](../../examples/07_struct_array_callbacks/README.en.md). See also
[access control and validation](05-access-and-validation.md).
