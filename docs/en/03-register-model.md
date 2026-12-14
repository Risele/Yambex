# Register and bit map

[Русский](../ru/03-register-model.md)

## Purpose

Yambex describes the Modbus map with tables. This chapter covers the four table families, common macros,
sorting, address gaps, partial access, arrays, bit masks and full-write requirements.

Before starting, see:

- [00-overview.md](00-overview.md)
- [01-quick-start.md](01-quick-start.md)
- [02-integration-model.md](02-integration-model.md)

## Declaring a table

Use an [X-macro list](technical/x-macro.md) to define a field together with its access rules, validation
and post-write actions. It produces the same tables and can coexist with ordinary entries in one map.
The following sections use ordinary table declarations.

```c
static MB_TABLE(MbHoldingRegItem, holdings) = {
    HREG(0, 1, MB_TYPE_UINT16, &deviceData.unit),
    HREG(1, 2, MB_TYPE_FLOAT, &deviceData.pressure)
};
```

`MB_TABLE(Type, name)` combines the type, array name and storage placement. In C++11, a static, directly
addressable table automatically receives `constexpr`. In C99, with `MB_TABLE_IN_RAM` or on AVR, the
declaration uses `MB_TABLE_PRE` and `MB_TABLE_POST`. Use ordinary braces. No special end-of-table macro
is required. Use the same form for bit, access, value-validation and post-write handler tables.
`MB_TABLE_ARRAY(name)` passes the array and its element count to the builder. See the complete
[example covering all tables](../../examples/reference/mb_register_tables.h).

`MB_DEFINE_MAP` combines table categories, `MB_DECLARE_MAP` declares the binding in a shared header and
`MB_BIND_MAP` binds the map at startup. One description serves C99 and C++11. The source language and
storage determine when the map is prepared. [One map definition](technical/static-map-profile.md).

Specify `HREG` explicitly. A C type alone cannot determine wire word order, scaling or representation.
Declare permissions and handlers in separate tables. The declaration macro does not generate implicit
rules. All addresses here are zero-based Modbus offsets. Entering `40001` does not automatically produce
zero. Convert the device manual’s notation when defining the map.

Application structures do not need packing. Field pointers and `offsetof` account for their actual
alignment. The structure’s `sizeof` does not determine the map length. Define conversion explicitly for
compound types so that alignment padding does not enter the protocol data.

## Four table families

Yambex uses a separate table for each Modbus address space.

| Modbus address space | Contents | Table entry type |
| --- | --- | --- |
| Holding Registers | Read/write 16-bit registers | `MbHoldingRegItem` |
| Input Registers | Read-only 16-bit registers | `MbInputRegItem` |
| Coils | Read/write bits | `MbCoilItem` |
| Discrete Inputs | Read-only bits | `MbDiscreteInputItem` |

Each table is a C array containing only actual descriptors. The array binding stores the entry count in
`MbTableRefs`.

```c
static uint16_t g_temperature_c10;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0, 1, MB_TYPE_UINT16, &g_temperature_c10),
};
```

## What a table entry describes

One table entry specifies:

- the starting Modbus address
- the range length
- the data type
- a pointer to a value or array
- optional getters and setters
- an optional full-write flag for Holding Registers and Coils.

For registers, measure the length in 16-bit Modbus registers. For Coils and Discrete Inputs, measure the
length in Modbus bits.

### Descriptor length

By default, the compact length field limits one entry to `127` registers or bits. If one
`HREG`/`IREG`/`COIL`/`DI` needs a longer range, define this empty macro:

```c
#define MB_EXTENDED_DESCRIPTOR_ROWS
```

It expands the length field from 8 to 16 bits and raises the limit to `32767`. The most significant bit
still holds `write_full`. Declare entries with the supplied `HREG*`, `IREG*`, `COIL*` and `DI*` macros.
In compact mode they reject lengths above `127` at compile time. In a manually initialized C structure,
the length can be truncated before `mbBuildMap(...)` is called.

## Pointers, getters and setters

For a simple value, supply a pointer:

```c
static uint16_t g_temperature_c10;

HREG(0, 1, MB_TYPE_UINT16, &g_temperature_c10)
```

For application-specific behavior, supply a getter and a setter:

```c
HREG(0, 1, MB_TYPE_UINT16, NULL, read_speed, write_speed)
```

A single entry can use both a pointer and a callback. For example, read through a pointer and write
through a setter:

```c
HREG(0, 1, MB_TYPE_UINT16, &g_temperature_c10, NULL, write_temperature_checked)
```

Or read through a getter and write through a pointer:

```c
HREG(0, 1, MB_TYPE_UINT16, &g_temperature_c10, read_temperature_from_sensor, NULL)
```

For each direction:

- if the getter is absent, use the pointer to read
- if the setter is absent, use the pointer to write
- if a callback is present, use it for that direction.

Every writable Holding Registers or Coils entry must have a pointer to writable memory or a setter.
Binding a writable area to `const` data is an integration error.

### Readable maps and synchronization

Use a direct pointer to a named application field or array whenever practical. For concurrent updates,
use a mutex shared with all producers. A separate Modbus data store is optional. For the locking
requirements, see
[direct access under a mutex](02-integration-model.md#direct-data-access-under-a-mutex).

The entry should make the address, type and purpose of the data clear. Avoid replacing named fields with
expressions such as `snapshot.bytes + address * 2` or reusing the same storage for different groups
depending on the request. Macros and shared field lists are suitable when they preserve this
relationship and make verification easier.

## Holding Registers

Holding Registers support both reading and writing. Main macros:

```c
HREG(addr, len, type, pointer)
HREG(addr, len, type, pointer, getter, setter)
HREG_F(addr, len, type, pointer, write_full)
HREG_F(addr, len, type, pointer, getter, setter, write_full)
```

`HREG_F(...)` takes an explicit `write_full` flag. Select either `0` or `1` as the final argument.

If `write_full` is `1`, the write must cover the entire data item. Use this for multi-register values
that could become invalid if only part of the value changes.

Example:

```c
static uint32_t g_counter32;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG_F(10, 2, MB_TYPE_UINT32, &g_counter32, 1),
};
```

Here `MB_TYPE_UINT32` occupies two Modbus registers. The `write_full` policy determines what happens if
a write covers only one of them.

For register arrays declared with `HREG_A_F(...)`, the `write_full` flag applies to each array element
individually. For example, each `MB_TYPE_FLOAT` element occupies two Modbus registers. Writing one whole
`float` is a full write. Writing only one register of that `float` is partial.

The same rule applies to every fixed-width register type for which `mbDataTypeDefaultWordCount(type)`
returns a nonzero element width. For `MB_TYPE_STRING` and other types without fixed width, `write_full`
requires the entire entry window to be written.

## Input Registers

Input Registers support reads only. Main macros:

```c
IREG(addr, len, type, pointer)
IREG(addr, len, type, pointer, getter)
```

There is no setter for Input Registers because Modbus defines no write for this area.

Example:

```c
static uint16_t g_temperature;

static MB_TABLE_PRE MbInputRegItem g_inputs[] MB_TABLE_POST = {
    IREG(0, 1, MB_TYPE_UINT16, &g_temperature),
};
```

## Register arrays

Use these macros for scalar arrays:

```c
HREG_A(addr, type, array, count)
HREG_A_FROM(addr, type, array, first, count)
HREG_A_F(addr, type, array, count, write_full)
HREG_A_F_FROM(addr, type, array, first, count, write_full)

IREG_A(addr, type, array, count)
IREG_A_FROM(addr, type, array, first, count)
```

`count` counts array elements. It does not count bytes or Modbus registers. The element type determines
its width in Modbus registers.

Select a macro as follows:

- `HREG_A(...)` and `IREG_A(...)` expose an array starting at element zero
- `HREG_A_FROM(...)` and `IREG_A_FROM(...)` expose a window starting at element `first`
- `HREG_A_F(...)` adds `write_full`, which requires whole elements for fixed-width register arrays
- `HREG_A_F_FROM(...)` combines an array window with `write_full`.

| Type | Registers per element |
| --- | ---: |
| `MB_TYPE_UINT8`, `MB_TYPE_INT8` | 1 |
| `MB_TYPE_UINT16`, `MB_TYPE_INT16` | 1 |
| `MB_TYPE_UINT32`, `MB_TYPE_INT32`, `MB_TYPE_FLOAT` | 2 |
| `MB_TYPE_UINT64`, `MB_TYPE_INT64` | 4 |

Example:

```c
static uint16_t g_samples[150];

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG_A_FROM(100, MB_TYPE_UINT16, g_samples, 145, 5),
};
```

This entry exposes `g_samples[145]..g_samples[149]` as Modbus registers `100..104`.

`HREG_A(...)` describes a contiguous scalar array. For the same named field in each element of a
structure array, use `HREG_FIELD_A(...)` as described below. To transfer a whole structure as an
application-defined type, see the [type guide](04-data-types-and-callbacks.md).

## Fields in an array of structures

In [example 15](../../examples/15_channel_map/README.en.md), consecutive registers hold the values of the same field across three channels. See [main.c](../../examples/15_channel_map/main.c) for the `Channel` structure, the channel array and the Modbus tables.

Use one macro for repeated entries with direct pointers:

```c
static MB_TABLE_PRE MbHoldingRegItem holdings[] MB_TABLE_POST = {
    HREG_FIELD_A(38, MB_TYPE_UINT16, deviceData.emcc, unit, 6),
    HREG_FIELD_A(44, MB_TYPE_UINT16, deviceData.emcc, gas, 6),
    HREG_FIELD_A(50, MB_TYPE_FLOAT, deviceData.emcc, threshold[0], 6),
    HREG_FIELD_A(62, MB_TYPE_FLOAT, deviceData.emcc, threshold[1], 6),
};
```

Here `deviceData.emcc` is an actual array of at least six structures. Fields `unit` and `gas` have type
`uint16_t`. Field `threshold` is an array of `float`. The first entry exposes `emcc[0].unit` through
`emcc[5].unit` at addresses `38` through `43`. The third exposes `threshold[0]` from those same elements
at addresses `50, 52, …, 60`. The structure size and padding between fields do not affect the map.

The macro expands into `count` ordinary descriptors. Each points to the original field. Expansion
creates neither data copies nor getters or setters. The table occupies the same storage as individually
declared entries. The application must still synchronize access, for example by sharing a mutex with
tasks that update these fields. The macro does not lock the data or make the group atomic.

Available forms:

```c
HREG_FIELD_A(addr, type, array, field, count)
HREG_FIELD_A_FROM(addr, type, array, field, first, count)
HREG_FIELD_A_F(addr, type, array, field, count, write_full)
HREG_FIELD_A_F_FROM(addr, type, array, field, first, count, write_full)
IREG_FIELD_A(addr, type, array, field, count)
IREG_FIELD_A_FROM(addr, type, array, field, first, count)
```

`_FROM` starts at index `first` and retains `addr` as the first address. For example,
`HREG_FIELD_A_FROM(100, MB_TYPE_UINT16, deviceData.emcc, unit, 2, 3)` exposes elements `2` through `4`
at addresses `100` through `102`. With `write_full = 1`, the `_F` forms require a full write of each
affected field. For `float`, a full write covers both registers of one value. It need not cover every
field in the group. Follow the call with a comma as you would for `HREG(...)`.

Requirements:

- `count` must be an unsuffixed decimal integer from `1` through `256` or a macro expanding to such an
  integer. For example, `#define EMCC_COUNT 6` is valid. `6u`, `(6)`, `3 + 3`, `sizeof(...)` and
  enumeration constants are invalid here. The preprocessor uses the count to select an expansion. Split
  a longer array into several nonoverlapping `_FROM` windows.
- `addr` and `first` must be nonnegative integer constant expressions. Pass an actual fixed-size array
  for `array`. A pointer is insufficient. Keep the object valid for the lifetime of the map.
- `field` selects a scalar of built-in type `uint8_t`, `int8_t`, `uint16_t`, `int16_t`, `uint32_t`,
  `int32_t`, `float`, `uint64_t` or `int64_t`. The `MB_TYPE_*` variants with explicit byte order, a
  nested field such as `settings.limit` and an element such as `threshold[0]` are valid. Compound fields
  whose types appear in `YAMBEX_USER_TYPES` are also valid, as shown below. These macros cannot describe
  unregistered structures, strings, entire arrays or C bit-fields.
- Specify `type` as an `MB_TYPE_*` identifier or a macro expanding to one. Do not pass a numeric ID, an
  expression or an additional enumeration constant in place of the type name. Expansion uses the name to
  select metadata.
- Holding Registers fields must be writable. Input Registers can reference `const` data. For application
  callbacks, use the ordinary `HREG(...)` and `IREG(...)` forms.

Before narrowing to `uint16_t`, compile-time checks cover field size, `MB_LONGEST_TYPE_BYTES`, the outer
array window and the final address, including `65535`. C++11 and C11 also check the field against the
registered type. With GCC, this check is available in C99 as well. Other C99 compilers check size.
Verify type compatibility separately. C++11 and GCC reject a pointer passed in place of an array. With
other C compilers, the caller must enforce this requirement. Check indices inside `field`, such as
`threshold[0]`. The macros do not check nested array bounds.

See [Macro expansion](technical/macro-dispatch.md#expanding-fields-of-an-array) for details.

### Binding a scalar, an array and a nested field

```c
#include "yambex.h"

typedef struct { float limit; } ChannelSettings;
typedef struct {
    uint16_t status;
    ChannelSettings settings;
} Channel;

static uint16_t mode;
static uint16_t samples[3];
static Channel channels[2];

static MB_TABLE(MbHoldingRegItem, holdings) = {
    HREG(40, 1, MB_TYPE_UINT16, &mode),
    HREG_A(41, MB_TYPE_UINT16, samples, 3),
    HREG_FIELD_A_F(44, MB_TYPE_FLOAT, channels, settings.limit, 2, 1),
};
static MB_TABLE(MbRegValidationRule, checks) = {
    VREG_RANGE_F(44, 4, 0.0f, 100.0f),
};
MB_DEFINE_MAP(channelMap,
    MB_MAP_HOLDING(holdings),
    MB_MAP_HOLDING_VALIDATIONS(checks));
```

Address 40 selects `mode`, 41–43 select the three samples, and 44–45 and 46–47 select
`channels[0].settings.limit` and `channels[1].settings.limit`, respectively. The native
distance between the two limits is `sizeof(Channel)` bytes, including any padding. The wire
addresses advance by two registers because the type is `MB_TYPE_FLOAT`. If a device specification
puts the second limit at 52, declare two `HREG_F` rows at 44 and 52 or use `MB_TABLE_REPEAT` with
explicit address arithmetic. In that case, declare a separate two-register validation rule at each
address so that the rule ranges cover only mapped values.

Call `MB_BIND_MAP(&mb, channelMap)` after a successful `mbInit` and stop initialization if binding
fails. Map preparation checks descriptor layout at compile time for directly addressable static
C++11 tables, or at binding in the ordinary builder with table validation enabled. During a write,
`write_full=1` requires both registers of each affected limit. `VREG_RANGE_F` checks each decoded
limit independently against the inclusive bounds with register range validation enabled.

### Composite field with a registered type

Given the following application catalog:

```c
#define YAMBEX_USER_TYPES(X) \
    X(MEASUREMENT, 0x80u, DeviceMeasurement, measurement, 4u, \
      ModbusMeasurementCodec, ModbusMeasurementCodec)
```

the map can use a single entry:

```c
HREG_FIELD_A(5, MB_TYPE_MEASUREMENT, deviceData.emcc, measurement, 6),
```

This creates six descriptors, each four registers wide, with addresses `5, 9, 13, 17, 21, 25` and
pointers to `emcc[i].measurement`. Declare `DeviceMeasurement` and the conversion functions in the
application type header. Use one function for both directions only if it implements both conversions.
Otherwise specify different functions in the catalog. Include this catalog through the common
configuration for every application and library translation unit.

The descriptor length comes from `words`. The size of the native object comes from
`sizeof(DeviceMeasurement)`. For example, a 6-byte object can have an 8-byte wire representation. The
stride between structures in the array can differ from either size. The macro does not calculate field
pointers from the Modbus length. The usual catalog and `MB_LONGEST_TYPE_BYTES` capacity requirements
apply. The checks cover both the native object and the wire representation.

`IREG_FIELD_A`, `_FROM` and the `_F` variants are supported. A full write covers all registers of one
compound value. The standard conversions, partial-write rules and write policies apply. The macro
creates no separate array or snapshot. It uses `MbValue` working storage as for an ordinary `HREG`. On
an C99 compiler without type-compatibility checking, size is checked automatically. Verify the type
separately.

For compound entries or a custom layout, you can also use:

```c
#define EMCC_MEASUREMENT_ROW(index, base) \
    HREG((base) + 4U * (index), 4, MB_TYPE_MEASUREMENT, \
         &deviceData.emcc[index].measurement)
static MB_TABLE_PRE MbHoldingRegItem holdings[] MB_TABLE_POST = {
    MB_TABLE_REPEAT(6, EMCC_MEASUREMENT_ROW, 5),
};
#undef EMCC_MEASUREMENT_ROW
```

This produces the same addresses and pointers as the single-line form above. The application macro can
specify another address stride, different fields and data callbacks. Check custom address arithmetic and
indices yourself. `MB_TABLE_REPEAT` only repeats entries. For identical compound fields, prefer
`HREG_FIELD_A` with metadata and bounds checks.

## Coils

Coils support bit reads and writes. The application can store them as individual Boolean values or bit
masks.

Main macros:

```c
COIL(addr, bit_count, bit_type, pointer)
COIL(addr, bit_count, bit_type, pointer, getter, setter)
COIL_F(addr, bit_count, bit_type, pointer, write_full)
COIL_F(addr, bit_count, bit_type, pointer, getter, setter, write_full)
```

Use `bit_type` to select storage:

| Type | Application storage |
| --- | --- |
| `MB_BIT_TYPE_BOOL` | One byte per Modbus bit |
| `MB_BIT_TYPE_BITFIELD8` | Bit mask in `uint8_t` |
| `MB_BIT_TYPE_BITFIELD16` | Bit mask in `uint16_t` |
| `MB_BIT_TYPE_BITFIELD32` | Bit mask in `uint32_t` |
| `MB_BIT_TYPE_BITFIELD64` | Bit mask in `uint64_t` |

Example using a bit mask:

```c
static uint8_t g_relay_mask;

static MB_TABLE_PRE MbCoilItem g_coils[] MB_TABLE_POST = {
    COIL(0, 8, MB_BIT_TYPE_BITFIELD8, &g_relay_mask),
};
```

Here one `uint8_t` holds 8 Coils. Bit `0` of the value corresponds to the first Coil in the table entry.

Example using individual Boolean values:

```c
static uint8_t g_relay_state[4];

static MB_TABLE_PRE MbCoilItem g_coils[] MB_TABLE_POST = {
    COIL(20, 4, MB_BIT_TYPE_BOOL, g_relay_state),
};
```

Each array element stores one Modbus bit.

## Discrete Inputs

Discrete Inputs support reads only. They use the Coil storage formats without a setter.

Main macros:

```c
DI(addr, bit_count, bit_type, pointer)
DI(addr, bit_count, bit_type, pointer, getter)
```

Example:

```c
static uint16_t g_input_mask;

static MB_TABLE_PRE MbDiscreteInputItem g_inputs[] MB_TABLE_POST = {
    DI(0, 16, MB_BIT_TYPE_BITFIELD16, &g_input_mask),
};
```

## Coils and Discrete Inputs arrays

Use these array macros for bit address spaces:

```c
COIL_A(addr, bit_type, array, count)
COIL_A_FROM(addr, bit_type, array, first, count)
COIL_A_F(addr, bit_type, array, count, write_full)
COIL_A_F_FROM(addr, bit_type, array, first, count, write_full)

DI_A(addr, bit_type, array, count)
DI_A_FROM(addr, bit_type, array, first, count)
```

For `MB_BIT_TYPE_BOOL`, `count` counts Modbus bits. For `MB_BIT_TYPE_BITFIELD8/16/32/64`, `count` counts
array elements. The number of Modbus bits is `count * mask_width`.

Example:

```c
static uint8_t g_masks[4];

static MB_TABLE_PRE MbCoilItem g_coils[] MB_TABLE_POST = {
    COIL_A(0, MB_BIT_TYPE_BITFIELD8, g_masks, 4),
};
```

This entry exposes 32 Coils in 4 elements of 8 bits each.

## Bit fields in an array of structures

Use direct-pointer forms for the same named field in several structures:

```c
COIL_FIELD_A(addr, bit_type, array, field, count)
COIL_FIELD_A_FROM(addr, bit_type, array, field, first, count)
COIL_FIELD_A_F(addr, bit_type, array, field, count, write_full)
COIL_FIELD_A_F_FROM(addr, bit_type, array, field, first, count, write_full)
DI_FIELD_A(addr, bit_type, array, field, count)
DI_FIELD_A_FROM(addr, bit_type, array, field, first, count)
```

For example, for six devices:

```c
static MB_TABLE_PRE MbCoilItem coils[] MB_TABLE_POST = {
    COIL_FIELD_A(0, MB_BIT_TYPE_BOOL, deviceData.emcc, enabled, 6),
    COIL_FIELD_A(32, MB_BIT_TYPE_BITFIELD16, deviceData.emcc, flags, 6),
};
static MB_TABLE_PRE MbDiscreteInputItem inputs[] MB_TABLE_POST = {
    DI_FIELD_A(0, MB_BIT_TYPE_BOOL, deviceData.emcc, alarm, 6),
};
```

Fields `enabled` and `alarm` must have type `bool` or `uint8_t` and occupy one byte. Each occupies one
Modbus address. Field `flags` has type `uint16_t`. Each element occupies 16 addresses, so the
descriptors start at `32, 48, 64, 80, 96, 112`. For other mask widths, use `MB_BIT_TYPE_BITFIELD8/32/64`
and the corresponding unsigned integer type. Nested fields and array elements within a structure are
also valid.

Each call creates `count` ordinary descriptors. The `count` and `first` parameters, array lifetime,
outer bounds checks and compiler limitations are the same as for
[Holding Registers fields](#fields-in-an-array-of-structures). The macro also checks that the type is
enabled by `MB_LONGEST_BIT_TYPE_BYTES`. Coil fields must be writable. Discrete Inputs can reference
`const`.

`BITFIELD*` exposes the entire mask. It cannot select one bit within it. C bit-fields such as
`unsigned alarm : 1` are unsupported because they have no address. With `write_full = 1`, a write must
cover each affected mask in full. Without this flag, a partial write preserves the other bits under the
usual core rules. Tasks that change adjacent bits in the same mask must use the shared mutex too. These
macros add no copying, locking or atomic operations.

See the [rules chapter](05-access-and-validation.md#repeating-rule-entries) for repeated access,
validation, post-write and broadcast permission entries.

## Sorting, overlaps and table size

Addresses lie in the range `0..65535`. The final address of a nonempty range must not exceed `65535`. A
range can end at `65535`.

Apply these table rules:

- sort entries by ascending Modbus address
- keep entry ranges disjoint
- give each entry a nonzero length
- supply the exact active entry count for each bound table
- keep access rule ranges disjoint and consistent with the data tables
- sort validation rules by nondecreasing `first_addr`. Rules can overlap, in which case the same address
  undergoes several checks in sequence.

`mbBuildMap(...)` is the map builder. Category binding functions take explicit pointer/count pairs. For
an actual C/C++ array, `MB_TABLE_ARRAY(array)` calculates the active count with `sizeof`. For a pointer,
pass the pointer and count explicitly. The builder visits exactly `active_count` entries without looking
for a sentinel. In C++, constant-expression checks can catch some errors before the map builder runs.

## Address gaps in the map

Entries can be contiguous or separated by gaps.

Example:

```c
static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0, 1, MB_TYPE_UINT16, &g_a),
    HREG(10, 1, MB_TYPE_UINT16, &g_b),
};
```

Addresses `1..9` are unmapped in this example.

The configuration determines what happens if a read or write spans a gap:

- without gap support, a request spanning an unmapped address returns a Modbus exception
- with gap support, a read can return the configured fill value
- a write spanning a gap can be rejected or partially ignored, depending on the build policy.

See the [configuration reference](06-configuration.md) for the exact settings.

## Partial reads and writes

Partial reads are permitted. For example, if `uint32_t` occupies two Modbus registers, the client can
read either register separately.

Partial-write behavior depends on the address space and entry flags:

- an ordinary Holding Registers or Coils range permits partial writes
- an entry marked `write_full = 1` has special partial-write handling
- for fixed-width register arrays, full-write checks apply per element. A complete `uint32` or `float`
  can be written individually, but half an element is incomplete
- under the strict policy, an incomplete write to a full-write item returns a Modbus exception
- under the skip policy, that item remains unchanged and the client receives a normal write
  acknowledgment.

For critical multi-register values, use the strict policy when success must confirm that the value was
applied.

## Macro reference

| Task | Macro |
| --- | --- |
| Holding Register through a pointer | `HREG(addr, len, type, pointer)` |
| Holding Register through a getter and setter | `HREG(addr, len, type, pointer, getter, setter)` |
| Holding Register requiring a full write | `HREG_F(...)` |
| Input Register through a pointer | `IREG(addr, len, type, pointer)` |
| Input Register through a getter | `IREG(addr, len, type, pointer, getter)` |
| Holding Registers array | `HREG_A(...)`, `HREG_A_FROM(...)` |
| Holding Registers array requiring whole-element writes | `HREG_A_F(...)`, `HREG_A_F_FROM(...)` |
| Same named field in each element of a structure array | `HREG_FIELD_A(...)`, `IREG_FIELD_A(...)` and the `_FROM` and `_F` variants |
| Input Registers array | `IREG_A(...)`, `IREG_A_FROM(...)` |
| Coil through a pointer | `COIL(addr, bit_count, bit_type, pointer)` |
| Coil through a getter and setter | `COIL(addr, bit_count, bit_type, pointer, getter, setter)` |
| Coil requiring a full write | `COIL_F(...)` |
| Discrete Input through a pointer | `DI(addr, bit_count, bit_type, pointer)` |
| Discrete Input through a getter | `DI(addr, bit_count, bit_type, pointer, getter)` |
| Coil array | `COIL_A(...)`, `COIL_A_FROM(...)` |
| Coil array requiring a full-entry write | `COIL_A_F(...)`, `COIL_A_F_FROM(...)` |
| Discrete Inputs array | `DI_A(...)`, `DI_A_FROM(...)` |
| Register access rule | `AREG(first_addr, reg_count, read_level, write_level)` |
| Bit access rule | `ABIT(first_addr, bit_count, read_level, write_level)` |
| Permitted Holding Register value range | `VREG_RANGE_U(...)`, `VREG_RANGE_S(...)`, `VREG_RANGE_F(...)` |
| Allowed-bit mask for a Holding Register | `VREG_MASK(...)` |
| List of permitted Holding Register values | `VREG_LIST_REF(...)` |
| Custom Holding Register validation | `VREG_USER(...)` |
| Validation of a Coil write | `VCOIL(...)`, `VCOIL_USER(...)`, `VCOIL_MASK(...)` |

## Common errors

| Symptom | Likely cause | What to check |
| --- | --- | --- |
| `mbBuildMap(...)` returns an error | Invalid table pointer/count pair | Check the array form or the function with the `Count` suffix |
| `mbBuildMap(...)` returns an error | Entries are out of order | Check entry start addresses |
| `mbBuildMap(...)` returns an error | Ranges overlap | Check each entry’s address and length |
| Reads succeed but writes fail | The entry has no write path | Check for a writable pointer or a setter |
| Coils appear in the wrong order | Bit-mask storage and Boolean-array storage were confused | Compare `MB_BIT_TYPE_BOOL` and `MB_BIT_TYPE_BITFIELD*` |
| The array spans the wrong number of addresses | `count` was interpreted as bytes | `count` counts array elements |
| A structure cannot be mapped with `HREG_A` | `HREG_A` is intended for scalar arrays | Use `HREG_FIELD_A` for individual fields or an application type for the entire structure |

## Binding map fields

Choose the [data representation](04-data-types-and-callbacks.md) and
[field access method](../CONTEXT_GUIDE_EN.md). Then define the
[access and validation rules](05-access-and-validation.md).

To select a table form, see the [entry reference](../registers/REGISTER_CAPABILITIES_EN.md). For
preparation order in C99 and C++11, see the [static map guide](technical/static-map-profile.md). For a
field and its rules in one entry, use an [X-macro definition](technical/x-macro.md).

[Register read diagram](../UML_DIAGRAMS.en.md#reading-registers).
