# 02. Data types

[Русский](README.md)

## Purpose

One Holding Registers map exposes several data types:

- `MB_TYPE_UINT8`;
- `MB_TYPE_UINT16`;
- `MB_TYPE_UINT32`;
- `MB_TYPE_FLOAT`;
- `MB_TYPE_STRING`;
- a user-defined structure, `PressureTriple`.

The desktop program implements the structure as a Yambex user-defined type. `PC/yambex_user_types.h`
contains the structure, conversion functions and `YAMBEX_USER_TYPES` entry. The library generates the
type enumeration, `MbValue` and conversion dispatch.

## Modbus map

| Address | Length | Type | Meaning |
| --- | ---: | --- | --- |
| `0` | 1 | `MB_TYPE_UINT8` | Device mode |
| `1` | 1 | `MB_TYPE_UINT16` | Pressure in kPa |
| `2` | 2 | `MB_TYPE_UINT32` | Pulse counter |
| `4` | 2 | `MB_TYPE_FLOAT` | Temperature |
| `6` | 4 | `MB_TYPE_STRING` | Device name, 8 bytes |
| `20` | 6 | `MB_TYPE_EXAMPLE_PRESSURE_TRIPLE` | Three `float` pressure values |

The Arduino versions use the built-in types in the first five entries. For a custom type, pass the same
`YAMBEX_USER_TYPES_HEADER` to both the sketch and the library core.

## Directories

| Directory | Purpose |
| --- | --- |
| `PC` | Complete example, including the user-defined structure |
| `Arduino_AVR` | Built-in types on Arduino AVR |
| `Arduino_STM32` | Built-in types on Arduino STM32 |
| [STM32_bare_metal](STM32_bare_metal/README.en.md) | C template using built-in types |

## Before you start

- [../../docs/ru/03-register-model.md](../../docs/en/03-register-model.md)
- [../../docs/ru/04-data-types-and-callbacks.md](../../docs/en/04-data-types-and-callbacks.md)
- [../../docs/ru/06-configuration.md](../../docs/en/06-configuration.md)

## Building on a desktop computer

Run these Bash commands from the package root.

```bash
mkdir -p build
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/yambex.c \
  -o build/yambex_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_frame.c \
  -o build/mb_frame_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_map.c \
  -o build/mb_map_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_bit_pipeline.c \
  -o build/mb_bit_pipeline_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_register_pipeline.c \
  -o build/mb_register_pipeline_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_access.c \
  -o build/mb_access_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -c examples/02_datatypes/PC/pc_example_transport.c \
  -o build/pc_example_transport_02.o
g++ -Wall -Wextra -std=c++11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  examples/02_datatypes/PC/datatypes_pc.cpp \
  build/yambex_02_datatypes.o build/mb_frame_02_datatypes.o build/mb_map_02_datatypes.o \
  build/mb_bit_pipeline_02_datatypes.o build/mb_register_pipeline_02_datatypes.o build/mb_access_02_datatypes.o \
  build/pc_example_transport_02.o \
  -o build/02_datatypes_pc
build/02_datatypes_pc
```

Set `YAMBEX_USER_TYPES_HEADER` when compiling both the core and the example. All translation units must
see the same type catalog.

The application must implement `yambexPressureTripleCodec(...)` in `yambex_user_types.h`. The catalog
associates it with `PressureTriple`. The library cannot infer the wire byte order of each field from a C
structure. The permutation in this example is reversible, so the catalog uses one conversion function
for both directions.

## Expected result

The desktop example prints replies for built-in types and the custom `PressureTriple` structure. It then
writes the entire structure through a direct `value_ptr` entry and changes a separate scalar pressure
register. The final lines should show:

- `pressure after write=1200`;
- `pressure triple after write: 2.50 2.00 0.50`.

## Transport notes

For Arduino and STM32, the UART code shows where to receive bytes, detect a frame boundary and call
`mbProcessFrame(...)`. Select the pins, UART and inter-byte gap for your board and line speed.

## Limitations

This example binds one custom structure with a direct pointer. The register model guide shows how to use
`HREG_A(...)` and related macros for scalar arrays. A separate example uses callbacks, offsets and a
custom type for an array of structures. See
[../07_struct_array_callbacks/README.md](../07_struct_array_callbacks/README.en.md). Use `HREG_A(...)`
only for scalar arrays.
