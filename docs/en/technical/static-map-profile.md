# One map definition for C99 and C++11

[Русский](../../ru/technical/static-map-profile.md)

For each of the four Modbus address spaces, a 512-entry table was built with G++ 15.2, `-std=c++11` and
the default constant-expression depth limit. An access rule can cover the final address 65535 or an
entire contiguous range. The compiler rejects a map with a gap inside a rule range. A gap before the
start of the range is permitted.

The [X-macro field definition](x-macro.md) works with this preparation method. Ordinary entries and list
entries form one table. Validation checks the resulting map.

Define each table once with `MB_TABLE` and define the map with `MB_DEFINE_MAP`. `MB_BIND_MAP` binds it
to an instance. The map source language and storage setting determine how preparation works:

| Map source and storage | `MB_TABLE` declaration | `MB_DEFINE_MAP` preparation |
| --- | --- | --- |
| C++11 with static tables in directly addressable memory | `constexpr` | Compile-time checks and metadata |
| C99 or C11 | `MB_TABLE_PRE` / `MB_TABLE_POST` | `mbBuildAndBindMap` at binding |
| C++11 with `MB_TABLE_IN_RAM` | Writable table | `mbBuildAndBindMap` at binding |
| AVR, including C++11 | According to `MB_TABLE_IN_RAM`. Default `PROGMEM` | Builder using the appropriate read method |

The core and application can remain in C99. They call the same binding function regardless of the map
source language. The macro does not change the compiler language or duplicate the table definitions.
Master settings are independent. This mechanism prepares a Slave map. Start with
[example 12](../../../examples/12_static_map/README.en.md).

## Defining and binding a map

In the application’s common header:

```c
#include "yambex.h"
MB_DECLARE_MAP(deviceMap);
```

In one map source file that includes this header:

```c
static uint16_t speed;
static MB_TABLE(MbHoldingRegItem, holdings) = {
    HREG(0, 1, MB_TYPE_UINT16, &speed),
};
static MB_TABLE(MbRegAccessRule, access) = {
    AREG(0, 1, 0, RO),
};
MB_DEFINE_MAP(deviceMap,
    MB_MAP_HOLDING(holdings),
    MB_MAP_HOLDING_ACCESS(access));
```

After `mbInit` succeeds:

```c
if (MB_BIND_MAP(&mb, deviceMap) != 0) {
    /* Stop initialization of this instance and report the map error. */
}
```

This source is the same for C99, C11 and C++11. For C++, compile the map file with the C++ compiler or
select C++ in its per-file options. Renaming `.c` to `.cpp` suffices only when the build selects the
language by extension. Other C++ files in the project do not change how the map file is compiled.

`MB_DECLARE_MAP` declares `mbMapBind_deviceMap` with C-compatible linkage. `MB_DEFINE_MAP` defines the
function and an internal map object. The name `deviceMap` is not an external variable. Do not put
`static` before `MB_DEFINE_MAP` or define the same map in several translation units. `MB_BIND_MAP` calls
a function returning `int8_t`. `0` indicates success and `-1` failure. The instance pointer expression
is evaluated once.

For a static C++11 map, `MB_BIND_MAP` only checks for a non-null pointer and calls `mbBindMap`. An
invalid map fails at compile time. There is no implicit fallback to runtime construction. `speed` data
remain writable. The descriptors and pointers are constant. No data copy is created.

With runtime construction, each `MB_BIND_MAP` validates the map. If the builder fails, the instance is
unbound. `MB_DISABLE_TABLE_VALIDATION` affects only runtime construction. It does not disable
`constexpr` checks.

**Bind maps at startup before communication begins.** Several instances can share one map. Stop every
instance using it before rebuilding it. The same applies before modifying tables in RAM. There is no
internal lock, lazy initialization or hidden ready flag. Data producers and request handlers must follow
the same mutex protocol.

## Table categories

Pass 1 to 15 categories to `MB_DEFINE_MAP` in any order. Include each at most once. An omitted category
is empty. Pass an actual array with a known size. In either language, a disabled or duplicate category
produces a compilation error. For a map with no tables at all, use the low-level API, `mbTableRefsInit`
/ `mbBuildMap`.

| Table | Macro |
| --- | --- |
| Holding Registers / Input Registers | `MB_MAP_HOLDING`, `MB_MAP_INPUT` |
| Coils / Discrete Inputs | `MB_MAP_COILS`, `MB_MAP_DISCRETE_INPUTS` |
| Holding Registers / Coils validation | `MB_MAP_HOLDING_VALIDATIONS`, `MB_MAP_COIL_VALIDATIONS` |
| Holding Registers / Input Registers access | `MB_MAP_HOLDING_ACCESS`, `MB_MAP_INPUT_ACCESS` |
| Coils / Discrete Inputs access | `MB_MAP_COIL_ACCESS`, `MB_MAP_DISCRETE_INPUT_ACCESS` |
| Broadcast ranges | `MB_MAP_HOLDING_BROADCAST`, `MB_MAP_COIL_BROADCAST` |
| Post-write handlers | `MB_MAP_POST_HANDLERS` |
| Post-write handler ranges | `MB_MAP_HOLDING_POST_WRITES`, `MB_MAP_COIL_POST_WRITES` |

Use the existing `HREG`, `IREG`, `COIL` and `DI` entries, structure-array field macros,
`MB_TABLE_REPEAT` and rule macros. Use `MB_TABLE` for every category. Ordinary `const` is insufficient
for C++11 compile-time operations on the array. The low-level `MB_TABLE_PRE` / `MB_TABLE_POST` macros
specify placement only. Using them manually does not enable `constexpr`.

Static map checks cover lengths, ordering, overlaps, the `65535` boundary, pointers, working value size,
rule coverage, validation kinds, access levels, broadcast ranges, handlers and masks. The width of a
user type comes from `YAMBEX_USER_TYPES` independently of the structure’s `sizeof`. Application
structures do not require packing.

The checks cannot prove the capacity or lifetime of an arbitrary pointed-to object, conversion
correctness or compliance with locking requirements. The application must ensure these conditions. A
large map can exceed the compiler’s `constexpr` evaluation limit and cause a build failure.

## Settings and source files

With default settings, the ordinary source list applies. `mb_map.c` includes the binding and lookup
implementation from `mb_map_runtime.c`. The compiler prepares a static C++11 map without requiring
`MB_STATIC_MAP_ONLY`. The builder remains available to other maps, including those defined in C99.

If every map is static and none needs the builder, define `MB_STATIC_MAP_ONLY` as an empty macro in the
common configuration header. Compile `mb_map_runtime.c` as a separate translation unit. `mb_map.c` is
empty in this profile and can remain in the source list. The option omits `mbBuildMap` and
`mbBuildAndBindMap`. It does not select the map source language.

Defining `MB_DEFINE_MAP` in C, with `MB_TABLE_IN_RAM` or on AVR is incompatible with
`MB_STATIC_MAP_ONLY` and causes a compile-time error. Core and application C files can use
`MB_DECLARE_MAP` / `MB_BIND_MAP` with this option. Define the map itself in a supported static C++11
configuration. Do not define `MB_STATIC_MAP_ONLY` according to `__cplusplus`. Use one library
configuration across all C and C++ translation units.

Rebuild all dependent modules after changing configuration. No intermediate generated file is needed.
The target compiler checks the metadata.

## Defining a static map explicitly

Use `yambex_static_map.hpp`, `MB_DEFINE_STATIC_MAP` and `mbStatic*` functions to create an external
`constexpr MbTableMap` explicitly. For a shared map definition, `yambex.h` automatically includes the
necessary declarations. Existing explicit calls to `mbBuildMap` keep their normal behavior.

Explicit API requires directly addressable static tables. It is unavailable on AVR with `PROGMEM`. On
AVR, the common API form selects the ordinary builder, which reads descriptors through `MB_TABLE_READ`.
On AVR, keep the prepared `MbTableMap` container in ordinary addressable memory. Do not place it in
`PROGMEM`.

## Processor, flash and RAM

Compile-time preparation removes startup traversal and structural table checks. Request processing still
uses the same `MbTableMap` lookup. Even with `MB_DISABLE_TABLE_VALIDATION`, the ordinary builder scans
the tables to determine their bounds. With compile-time preparation, the compiler performs this pass.

With `MB_STATIC_MAP_ONLY`, the build no longer needs the builder or its validation code. This can reduce
flash usage. The actual difference depends on configuration, compiler and removal of unused functions.

On STM32, a prepared `const MbTableMap` can reside in flash instead of a writable object in RAM. This
frees the map metadata’s RAM storage and places its immutable representation in flash. Descriptors
already in flash are not copied again. Device data, `MbBase`, working values and communication buffers
keep their sizes. Total flash use reflects both the removed code and the added static metadata.

Choose the compiler and table storage for the target device. Build
[example 12](../../../examples/12_static_map/README.en.md) with those settings.
