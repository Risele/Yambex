# 01. Minimal map

[Русский](README.md)

## Purpose

This example uses a small Holding Registers map to demonstrate the same integration steps on several
platforms.

## Modbus map

| Address | Length | Type | Meaning |
| --- | ---: | --- | --- |
| `0` | 1 | `MB_TYPE_UINT16` | Temperature in tenths of a degree |
| `1` | 2 | `MB_TYPE_FLOAT` | The same temperature as a `float` |

This example omits access levels, callbacks, strings, Coils, Discrete Inputs and post-write handlers.
Later examples introduce these features.

## Directories

| Directory | Purpose |
| --- | --- |
| `PC` | Check the map without a board by calling `mbProcessFrame(...)` directly |
| `Arduino_AVR` | Arduino Nano/Uno-style board with software UART |
| `Arduino_STM32` | Arduino STM32/BluePill-style board with hardware UART |
| [STM32_bare_metal](STM32_bare_metal/README.en.md) | C template for a project without Arduino |

## Building on a desktop computer

Run these Bash commands from the package root.

```bash
mkdir -p build
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c \
  -o build/yambex.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c \
  -o build/mb_frame.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c \
  -o build/mb_map.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c \
  -o build/mb_bit_pipeline.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c \
  -o build/mb_register_pipeline.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c \
  -o build/mb_access.o
gcc -Wall -Wextra -std=c11 -Iexamples/01_minimal_registers/PC -Isrc \
  -c examples/01_minimal_registers/PC/pc_example_transport.c \
  -o build/pc_example_transport_01.o
g++ -Wall -Wextra -std=c++11 -Iexamples/01_minimal_registers/PC -Isrc \
  examples/01_minimal_registers/PC/minimal_registers_pc.cpp \
  build/yambex.o build/mb_frame.o build/mb_map.o build/mb_bit_pipeline.o build/mb_register_pipeline.o build/mb_access.o \
  build/pc_example_transport_01.o \
  -o build/01_minimal_registers_pc
build/01_minimal_registers_pc
```

## Expected result

The example prints RTU requests and replies. It returns `0` if writing register `0` changes the
temperature from 235 to 250 tenths of a degree. After the write, FC03 returns `00 FA`.

## Before you start

- [../../docs/ru/01-quick-start.md](../../docs/en/01-quick-start.md)
- [../../docs/ru/02-integration-model.md](../../docs/en/02-integration-model.md)
- [../../docs/ru/07-platforms.md](../../docs/en/07-platforms.md)

## Expected RTU request

Read all three Holding Registers:

```text
01 03 00 00 00 03 CRC_LO CRC_HI
```

Write register `0`:

```text
01 06 00 00 00 FA CRC_LO CRC_HI
```

After this write, `temperature_tenths_c` is `250`, which represents `25,0 °C`.

## Notes

- The desktop program builds several RTU requests and prints their replies.
- The Arduino versions show where the transport calls `mbProcessFrame(...)`. The pins and UART depend on
  the device.
- The Arduino AVR version uses [SlashDevin/NeoSWSerial](https://github.com/SlashDevin/NeoSWSerial) for
  software UART on pins 8 and 9. Before building outside the Arduino IDE, install `NeoSWSerial` with the
  library manager.
- In the bare-metal version, implement the UART platform functions with the drivers for your board.
