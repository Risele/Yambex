# 05. Strings

[Русский](README.md)

## Purpose

The example exposes `MB_TYPE_STRING` as a fixed byte window in Holding Registers.

## Modbus map

| Address | Length | Type | Meaning |
| --- | ---: | --- | --- |
| `0` | 4 | `MB_TYPE_STRING` | Device name, 8 bytes |
| `10` | 4 | `MB_TYPE_STRING` | Batch label, 8 bytes |
| `20` | 4 | `MB_TYPE_STRING` | Desktop version with a writable label accessed through callbacks |

The client reads and writes exactly `len * 2` bytes. The length on the wire is fixed. If the string in
the storage referenced by the table is shorter than the window, Yambex pads reads with
`MB_STRING_PAD_CHAR`. A getter can return different text on successive reads. The Modbus window size
stays fixed.

## Platforms

| Directory | Purpose |
| --- | --- |
| `PC` | Self-checking string read and write example |
| `Arduino_AVR` | The same map for Arduino AVR |
| `Arduino_STM32` | The same map for Arduino STM32 |
| [STM32_bare_metal](STM32_bare_metal/README.en.md) | C template for a project without Arduino |

## Before you start

- [../../docs/ru/04-data-types-and-callbacks.md](../../docs/en/04-data-types-and-callbacks.md)
- [../../docs/ru/06-configuration.md](../../docs/en/06-configuration.md)

## Building on a desktop computer

Run these Bash commands from the package root.

```bash
mkdir -p build
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c \
  -o build/yambex_05_strings.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c \
  -o build/mb_frame_05_strings.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c \
  -o build/mb_map_05_strings.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c \
  -o build/mb_bit_pipeline_05_strings.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c \
  -o build/mb_register_pipeline_05_strings.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c \
  -o build/mb_access_05_strings.o
gcc -Wall -Wextra -std=c11 -Iexamples/05_strings/PC -Isrc \
  -c examples/05_strings/PC/pc_example_transport.c \
  -o build/pc_example_transport_05.o
g++ -Wall -Wextra -std=c++11 -Iexamples/05_strings/PC -Isrc \
  examples/05_strings/PC/strings_pc.cpp \
  build/yambex_05_strings.o build/mb_frame_05_strings.o build/mb_map_05_strings.o \
  build/mb_bit_pipeline_05_strings.o build/mb_register_pipeline_05_strings.o build/mb_access_05_strings.o \
  build/pc_example_transport_05.o \
  -o build/05_strings_pc
build/05_strings_pc
```

## Expected result

The desktop example should finish with `OK`. After the write, the device name should be `YAMBEX` and the
callback-backed label should be `CALLBK`. Reading returns exactly 8 bytes.

## Transport notes

For Arduino and STM32, the UART code shows where to receive bytes, detect a frame boundary and call
`mbProcessFrame(...)`. Select the pins, UART and inter-byte gap for your board and line speed.
