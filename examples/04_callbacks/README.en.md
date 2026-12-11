# 04. Getters and setters

[Русский](README.md)

## Purpose

This example uses register callbacks:

- the getter reads a value from the application’s `ctx`
- the setter validates a value and writes it only in the apply phase
- on failure, the setter returns a Modbus exception.

## Modbus map

| Address | Length | Type | Meaning |
| --- | ---: | --- | --- |
| `0` | 1 | `MB_TYPE_UINT16` | Measurement read through a getter |
| `1` | 1 | `MB_TYPE_UINT16` | Setpoint written through a setter |

The setter accepts values in `0..1000`. It rejects values above `1000`.

## Platforms

| Directory | Purpose |
| --- | --- |
| `PC` | Self-checking getter and setter example |
| `Arduino_AVR` | The same map for Arduino AVR |
| `Arduino_STM32` | The same map for Arduino STM32 |
| [STM32_bare_metal](STM32_bare_metal/README.en.md) | C template for a project without Arduino |

## Before you start

- [../../docs/ru/04-data-types-and-callbacks.md](../../docs/en/04-data-types-and-callbacks.md)
- [../../docs/ru/05-access-and-validation.md](../../docs/en/05-access-and-validation.md)

## Building on a desktop computer

Run these Bash commands from the package root.

```bash
mkdir -p build
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c \
  -o build/yambex_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c \
  -o build/mb_frame_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c \
  -o build/mb_map_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c \
  -o build/mb_bit_pipeline_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c \
  -o build/mb_register_pipeline_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c \
  -o build/mb_access_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Iexamples/04_callbacks/PC -Isrc \
  -c examples/04_callbacks/PC/pc_example_transport.c \
  -o build/pc_example_transport_04.o
g++ -Wall -Wextra -std=c++11 -Iexamples/04_callbacks/PC -Isrc \
  examples/04_callbacks/PC/callbacks_pc.cpp \
  build/yambex_04_callbacks.o build/mb_frame_04_callbacks.o build/mb_map_04_callbacks.o \
  build/mb_bit_pipeline_04_callbacks.o build/mb_register_pipeline_04_callbacks.o build/mb_access_04_callbacks.o \
  build/pc_example_transport_04.o \
  -o build/04_callbacks_pc
build/04_callbacks_pc
```

## Expected result

The desktop example should finish with `OK`. The output shows a getter call during a read, validation
and application of a valid write, and rejection of an invalid value.

## Transport notes

For Arduino and STM32, the UART code shows where to receive bytes, detect a frame boundary and call
`mbProcessFrame(...)`. Select the pins, UART and inter-byte gap for your board and line speed.
