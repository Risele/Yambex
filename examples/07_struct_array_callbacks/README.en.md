# 07. Array of structures

[Русский](README.md)

To expose the same named field across multiple structures, use `HREG_FIELD_A(...)` / `IREG_FIELD_A(...)`
with direct pointers. No callbacks are needed. See
[map example](../../docs/en/03-register-model.md#fields-in-an-array-of-structures). The example below
transfers a complete structure as an application-defined type.

The example exposes three `SensorChannel` objects as Holding Registers `300..320`. One element occupies
seven registers. The getter and setter select an element using `offset / SENSOR_CHANNEL_WORDS`. They do
not use `HREG_A(...)` for this purpose.

## Type and conversion

`yambex_user_types.h` contains the structure, the `yambexSensorChannelCodec(...)` function and the type
catalog. The library generates the identifier, `MbValue` field and conversion dispatch. The application
provides the conversion itself. One conversion function serves all elements in the array.

The desktop and bare-metal versions include a shared file through small headers. Each sketch directory
contains its own application declaration because the Arduino build isolates sketch sources. The library
header is shared.

## Iterating over the array

| Element | `offset` | Addresses |
| --- | ---: | --- |
| `sensors[0]` | 0 | `300..306` |
| `sensors[1]` | 7 | `307..313` |
| `sensors[2]` | 14 | `314..320` |

The callback receives the width of one element in `word_count`. The getter returns the structure in
native memory format. The core converts it and selects the requested words. For a partial write, the
core first reads the entire element, replaces the specified words and converts the complete object back.
The setter receives the complete updated `SensorChannel`. The original value must be available for this
operation.

## Platforms and build

The versions are `PC`, `Arduino_AVR`, `Arduino_STM32` and
[STM32_bare_metal](STM32_bare_metal/README.en.md). The last is a template for the device drivers. The
desktop example checks a two-element read, a single-word write in the second element and the calculated
offsets. Expect `OK`.

Pass the same `YAMBEX_USER_TYPES_HEADER` and header search directory to all modules. A definition in the
sketch alone is insufficient. The `lto-type-mismatch` diagnostic indicates inconsistent build settings
even if the exit code is zero.

Run the commands below in Bash. A build checks compilation only. Final hardware tests for this core are
pending.

### Desktop

```sh
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/yambex.c -o build/yambex_07_struct.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_frame.c -o build/mb_frame_07_struct.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_map.c -o build/mb_map_07_struct.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline_07_struct.o
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_register_pipeline.c -o build/mb_register_pipeline_07_struct.o
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_access.c -o build/mb_access_07_struct.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -c examples/07_struct_array_callbacks/PC/pc_example_transport.c \
  -o build/pc_example_transport_07.o

g++ -Wall -Wextra -std=c++11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  examples/07_struct_array_callbacks/PC/structure_array_callbacks_pc.cpp \
  build/yambex_07_struct.o build/mb_frame_07_struct.o build/mb_map_07_struct.o \
  build/mb_bit_pipeline_07_struct.o build/mb_register_pipeline_07_struct.o build/mb_access_07_struct.o \
  build/pc_example_transport_07.o \
  -o build/07_struct_array_callbacks_pc

./build/07_struct_array_callbacks_pc
```

### Arduino CLI

```sh
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328old \
  --library . --library /path/to/NeoSWSerial \
  --build-property 'compiler.c.extra_flags=-I/path/to/sketch -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h' \
  --build-property 'compiler.cpp.extra_flags=-I/path/to/sketch -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h' \
  examples/07_struct_array_callbacks/Arduino_AVR
```

For STM32, use the same C/C++ options and the FQBN for the selected board. Verify the pins, UART and RTU
frame boundaries on the device.

### Compiling the C template

```sh
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/yambex.c -o build/yambex_07_bare.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_frame.c -o build/mb_frame_07_bare.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_map.c -o build/mb_map_07_bare.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline_07_bare.o
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_register_pipeline.c -o build/mb_register_pipeline_07_bare.o
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_access.c -o build/mb_access_07_bare.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c examples/07_struct_array_callbacks/STM32_bare_metal/structure_array_callbacks_stm32.c \
  -o build/07_struct_array_callbacks_stm32.o
```

For details, see [structures and arrays](../../docs/en/04-data-types-and-callbacks.md).

Compare the [three-channel map](../../README.md#english). FC04 reads three consecutive status words even though other channel data separates adjacent status fields in memory.
