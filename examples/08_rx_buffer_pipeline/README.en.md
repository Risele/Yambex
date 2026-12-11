# 08. Receive buffer

[Русский](README.md)

## Purpose

This example implements the receive layer before Yambex:

- a frame can lie inside a larger contiguous buffer
- a frame in a ring buffer can wrap around the end of the array
- the application tracks the first byte of the Modbus frame and its length
- as bytes arrive, the application updates `MbRtuStreamCheck`
- after detecting the boundary, the application passes the frame to `mbProcessFrame(...)`.

## Modbus map

| Address space | Addresses | Purpose |
| --- | --- | --- |
| Holding Registers | `0` | Temperature in tenths of a degree |

## Platforms

| Directory | Purpose |
| --- | --- |
| `PC` | Self-checking receive-buffer example |

## What the example demonstrates

The desktop version checks:

- a complete valid frame
- a 4-byte prefix of a supported function that is still too short for a complete RTU request
- a frame addressed to another device
- a frame with an invalid CRC
- a valid frame wrapped around the end of a ring buffer.

## Before you start

- [../../docs/ru/02-integration-model.md](../../docs/en/02-integration-model.md)
- [../../docs/ru/09-rtu-stream-check.md](../../docs/en/09-rtu-stream-check.md)
- [../../docs/ru/practice/09-testing-and-diagnostics.md](../../docs/en/practice/09-testing-and-diagnostics.md)

## Ring buffer

The example uses one function for both cases. If the frame is contiguous within the ring, the function
returns a direct pointer into the buffer. If the frame wraps, the configuration determines how it is
processed.

Without `MB_FEATURE_FRAME_READER`, the transport makes a temporary contiguous copy and calls
`mbProcessFrame(...)`. With `MB_FEATURE_FRAME_READER`, the transport passes a read callback to
`mbProcessFrameFromReader(...)` and processes the wrapped frame without copying it.

## Building on a desktop computer

Run these Bash commands from the package root.

```sh
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c -o build/yambex_08.o

gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c -o build/mb_frame_08.o

gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c -o build/mb_map_08.o

gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline_08.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c -o build/mb_register_pipeline_08.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c -o build/mb_access_08.o

gcc -Wall -Wextra -std=c11 -Iexamples/08_rx_buffer_pipeline/PC -Isrc \
  -c examples/08_rx_buffer_pipeline/PC/pc_example_transport.c \
  -o build/pc_example_transport_08.o

gcc -Wall -Wextra -std=c11 -Iexamples/08_rx_buffer_pipeline/PC -Isrc \
  -c examples/08_rx_buffer_pipeline/PC/rx_buffer_transport.c \
  -o build/rx_buffer_transport_08.o

g++ -Wall -Wextra -std=c++11 -Iexamples/08_rx_buffer_pipeline/PC -Isrc \
  examples/08_rx_buffer_pipeline/PC/rx_buffer_pipeline_pc.cpp \
  build/yambex_08.o build/mb_frame_08.o build/mb_map_08.o \
  build/mb_bit_pipeline_08.o build/mb_register_pipeline_08.o build/mb_access_08.o build/pc_example_transport_08.o \
  build/rx_buffer_transport_08.o -o build/08_rx_buffer_pipeline_pc

./build/08_rx_buffer_pipeline_pc
```

The final line should read `OK`.

## Expected result

The desktop program should process only valid frames for its own address. For the 4-byte prefix, expect
the output line `stream=NOT_READY`. For the wrapped frame, expect `copied=1` in the default build and
`copied=0` with `MB_FEATURE_FRAME_READER` enabled.
