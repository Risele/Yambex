# One Slave map in C99 and C++11

[Русский](README.md)

Both languages use the same `MB_TABLE`, `MB_DEFINE_MAP`, `MB_DECLARE_MAP` and `MB_BIND_MAP` definitions.
`device_map.cpp` requires no C++-specific syntax. Compile the same file as C99, C11 or C++11. The core
and `main.c` remain in C99.

- In C++11, static tables automatically become `constexpr` and the compiler validates and prepares the
  map. Only `mbBindMap` remains for binding.
- In C99/C11, `mbBuildAndBindMap` checks the same tables at binding.
- `MB_TABLE_IN_RAM` selects writable tables and the ordinary builder in both languages. On AVR, the
  ordinary builder uses the appropriate table read method.

Direct pointers refer to fields in two `SensorData` structures. The map defines access, value checks, a
broadcast range and a post-write handler. No structure packing or data copy is required. The Modbus
width is independent of the native structure stride.

`main.c` substitutes a reply-copy callback for the transport. It reads two fields, writes register
`65535` and checks rejection of an invalid write. Success returns `0`. The example includes neither UART
drivers nor STM32 startup code.

## Standard build

Pass `src`, `examples/12_static_map` and `YAMBEX_PROJECT_CONFIG_HEADER=static_map_config.h` paths to all
translation units. The default profile omits `MB_STATIC_MAP_ONLY`. Either map source language is valid.

Compile as C99 or C11:

```text
src/yambex.c
src/mb_crc.c
src/mb_frame.c
src/mb_map.c
src/mb_register_pipeline.c
src/mb_bit_pipeline.c
src/mb_access.c
examples/12_static_map/main.c
```

For compile-time preparation, build `device_map.cpp` as C++11 and link all object files. The map does not require the C++ standard library. For an C99-only build, set the source language to C (`gcc -x c -std=c99`) or rename the file to `.c`. No second set of tables is needed. The file contents and `MB_BIND_MAP` call stay the same.

In IAR, select Cortex-M4 and the required language for the map file. Retain the device’s startup,
memory, hardware floating-point and diagnostic settings. A macro definition alone does not select the
compiler language.

## Omitting the runtime builder

If all device maps are prepared at compile time, enable `MB_STATIC_MAP_ONLY` in the common configuration
header. In the list above, replace `mb_map.c` with `mb_map_runtime.c`. In this mode, compile the map
file as C++11 with static, directly addressable tables. The core C files and `main.c` can still be
compiled as C. Use the same option in all translation units.

## Integrating into a product

Replace the demonstration data and addresses with the device map. Keep `MB_DECLARE_MAP(deviceMap)` in
the shared header for compatible linkage of the binding function. After `mbInit` succeeds, check the
result of `MB_BIND_MAP(&mb, deviceMap)`. The internal map object is not exported.

Bind all instances that use the map before communication starts. In C99 and RAM modes, each call
rebuilds shared metadata. Stop all users before rebinding.

The example is single-threaded. On the device, all data producers and Modbus handlers must use the
shared mutex. `configurationWritten` only increments a counter. The application handles flash writes and
delivery of background events. A static map still needs data synchronization.

For the full contract, see [shared map definition](../../docs/en/technical/static-map-profile.md).
