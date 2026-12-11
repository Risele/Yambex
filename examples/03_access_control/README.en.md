# 03. Access control

[Русский](README.md)

## Purpose

This example sets Holding Registers access levels and validates values before writing.

## Modbus map

| Address | Length | Type | Access | Meaning |
| --- | ---: | --- | --- | --- |
| `0` | 1 | `MB_TYPE_UINT16` | Public | Access code |
| `1` | 1 | `MB_TYPE_UINT16` | Read and write level `1` | Protected setting |

Access code `1234` raises the read and write levels to `1`. The protected setting also has a permitted
range of `0..1000`.

## Platforms

| Directory | Purpose |
| --- | --- |
| `PC` | Self-checking sequence covering access denial, access-code entry and level expiry |
| `Arduino_AVR` | The same map for Arduino AVR |
| `Arduino_STM32` | The same map for Arduino STM32 |
| [STM32_bare_metal](STM32_bare_metal/README.en.md) | C template for a project without Arduino |

## Before you start

- [../../docs/ru/05-access-and-validation.md](../../docs/en/05-access-and-validation.md)
- [../../docs/ru/04-data-types-and-callbacks.md](../../docs/en/04-data-types-and-callbacks.md)

## Building on a desktop computer

Run these Bash commands from the package root.

```bash
mkdir -p build
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c \
  -o build/yambex_03_access.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c \
  -o build/mb_frame_03_access.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c \
  -o build/mb_map_03_access.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c \
  -o build/mb_bit_pipeline_03_access.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c \
  -o build/mb_register_pipeline_03_access.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c \
  -o build/mb_access_03_access.o
gcc -Wall -Wextra -std=c11 -Iexamples/03_access_control/PC -Isrc \
  -c examples/03_access_control/PC/pc_example_transport.c \
  -o build/pc_example_transport_03.o
g++ -Wall -Wextra -std=c++11 -Iexamples/03_access_control/PC -Isrc \
  examples/03_access_control/PC/access_control_pc.cpp \
  build/yambex_03_access.o build/mb_frame_03_access.o build/mb_map_03_access.o \
  build/mb_bit_pipeline_03_access.o build/mb_register_pipeline_03_access.o build/mb_access_03_access.o \
  build/pc_example_transport_03.o \
  -o build/03_access_control_pc
build/03_access_control_pc
```

## Expected result

The desktop example should finish with `OK`. Before the access code is written, the protected register
must retain its value. After writing `1234`, a valid value succeeds and an out-of-range value is
rejected.

## Transport notes

For Arduino and STM32, the UART code shows where to receive bytes, detect a frame boundary and call
`mbProcessFrame(...)`. Select the pins, UART and inter-byte gap for your board and line speed.

Code `1234` demonstrates how to assign a level. The application must supply the device’s authentication
method and rules.
