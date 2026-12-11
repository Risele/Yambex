# 06. Bit areas

[Русский](README.md)

## Purpose

This example uses two storage formats for Coils and Discrete Inputs:

- a Boolean array with one byte per Modbus bit
- a bit mask in which one `uint8_t` holds eight Modbus bits.

The example also defines Coil access rules and checks values before a write.

## Modbus map

| Address space | Addresses | Purpose |
| --- | --- | --- |
| Coils | `0..3` | `uint8_t` array with one element per Modbus bit |
| Coils | `8..15` | One `uint8_t` bit mask |
| Coils | `20` | Protected write, requires write level `1` |
| Discrete Inputs | `0..3` | `uint8_t` array with one element per Modbus bit |
| Discrete Inputs | `8..15` | One `uint8_t` bit mask |

## Platforms

| Directory | Purpose |
| --- | --- |
| `PC` | Self-checking bit read and write example |
| `Arduino_AVR` | Example for Arduino Uno/Nano and `NeoSWSerial` |
| `Arduino_STM32` | Blue Pill example using STM32F103C8T6 with `Serial1` |
| [STM32_bare_metal](STM32_bare_metal/README.en.md) | C template for firmware integration |

## Before you start

- [../../docs/ru/03-register-model.md](../../docs/en/03-register-model.md)
- [../../docs/ru/05-access-and-validation.md](../../docs/en/05-access-and-validation.md)
- [../../docs/ru/07-platforms.md](../../docs/en/07-platforms.md)

## Building on a desktop computer

Run these Bash commands from the package root.

```sh
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c -o build/yambex_06.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c -o build/mb_frame_06.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c -o build/mb_map_06.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline_06.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c -o build/mb_register_pipeline_06.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c -o build/mb_access_06.o
gcc -Wall -Wextra -std=c11 -Iexamples/06_coils_bits/PC -Isrc \
  -c examples/06_coils_bits/PC/pc_example_transport.c \
  -o build/pc_example_transport_06.o
g++ -Wall -Wextra -std=c++11 -Iexamples/06_coils_bits/PC -Isrc \
  examples/06_coils_bits/PC/coils_bits_pc.cpp \
  build/yambex_06.o build/mb_frame_06.o build/mb_map_06.o \
  build/mb_bit_pipeline_06.o build/mb_register_pipeline_06.o build/mb_access_06.o build/pc_example_transport_06.o \
  -o build/06_coils_bits_pc
./build/06_coils_bits_pc
```

The final line should read `OK`.

## Expected result

The desktop example reads a Boolean array, a bit mask and Discrete Inputs. The protected Coil write
first fails the access check, then fails value validation. It succeeds once both checks pass.

## Transport notes

For Arduino and STM32, the UART code shows where to receive bytes, detect a frame boundary and call
`mbProcessFrame(...)`. Select the pins, UART and inter-byte gap for your board and line speed.
