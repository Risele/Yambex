# First Slave reply over RTU

[Русский](../ru/01-quick-start.md)

Build example 01 on your computer. The program submits a request to the library, captures the reply in
memory and prints both frames. Use Bash, GCC and G++ with C++11 support. Open a shell in the package
root, alongside `src` and `examples`. This example uses the default library configuration.

## How the example works

Unit 1 exposes temperature in Holding Registers. The first map entry binds address 0 to a variable in
tenths of a degree. The second spans addresses 1 and 2 and holds a `float` value.

```c
static uint16_t g_temperature_tenths_c = 235u;
static float g_temperature_c = 23.5f;
static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, &g_temperature_tenths_c),
    HREG(1u, 2u, MB_TYPE_FLOAT, &g_temperature_c),
};
```

1. Create an `MbBase` instance, an `MbTableMap` map and a separate output buffer. The example uses a
   96-byte buffer.
2. Pass address 1, the output buffer and the `capture_send` send callback to `mbInit`. In your firmware,
   check that the call returns 0. The example send callback copies the reply bytes to `g_response` and
   returns `MB_SEND_OK`.

```c
MbBase mb;
if (mbInit(&mb, 1u, g_tx, (uint16_t)sizeof(g_tx),
           capture_send, NULL, NULL) != 0) {
    return 1;
}
```

3. Bind the entries to the instance. `mbBuildAndBindMap` checks the table and builds the map. Start
   processing requests after the call succeeds.

```c
MbTableRefs refs = mbTableRefsInit();
mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
if (mbBuildAndBindMap(&mb, &g_map, &refs) != 0) {
    return 1;
}
```

4. Pass the complete input frame, including its CRC, to `mbProcessFrame(&mb, frame, len)`. The example
   does this in `pcExampleRunRequest`. Keep the input buffer valid until the call returns. Keep the map,
   table, data and output buffer valid for the lifetime of the instance.

## Build and run the program

The commands build six Slave core modules, the example transport and the C++ application. Make the
headers in `src/yambex` available along with `src/yambex.h`.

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

## Check the reply

For the first request, follow the direct map entry branch. The core reads the temperature through a
pointer and sends the reply to `capture_send`.

[![From an FC03 request to the RTU reply](../uml/svg/rtu_request_success_sequence.en.svg)](../uml/svg/rtu_request_success_sequence.en.svg)

| Step | Program sends | Expected result |
| --- | --- | --- |
| 1 | FC03, address 0, quantity 3 | After `01 03 06`, the first two data bytes are `00 EB` (235). The next four bytes hold the `float` value. |
| 2 | FC06, address 0, value `00 FA` | The device echoes the address and the value written. |
| 3 | FC03, address 0, quantity 1 | The complete reply is `01 03 02 00 FA 38 07`. The program prints `temperature_tenths_c=250` and returns 0. |

If map construction fails, check the width of each entry and the address order. If the request was
processed but no reply appears on the line, check the send status and buffer lifetime. In this example,
the send callback finishes by copying the bytes into memory. In firmware, the line adapter handles
transmission.

[Example 01 source](../../examples/01_minimal_registers/PC/minimal_registers_pc.cpp) ·
[Device data map](03-register-model.md) · [Firmware integration](02-integration-model.md)

[Successful RTU read diagram](../UML_DIAGRAMS.en.md#successful-rtu-read).
