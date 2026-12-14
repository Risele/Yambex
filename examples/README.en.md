# Yambex examples

[Русский](README.md)

**Start with a task.** Use 01 for the first Slave response, 15 for directly mapped structure arrays, 07 or `types` for custom data layouts and 11 for polling two devices. Example 13 covers the other end of the exchange, publishing Master results to application fields.

## Running on a PC

Use Python 3.10+ and GCC/G++ on PATH. From the package root run

```sh
python examples/run.py --list
python examples/run.py 15 fields bits types
python examples/run.py 11 11-async poll coexist
python examples/run.py
```

The last command builds and runs all 30 cases. The [runner](run.py) uses a temporary directory, separate build configurations and process exit codes. The commands open no serial ports or network connections. Table IDs are runner arguments. Source links open the code. Files under `tests/core` are executable checks with expected values. Supply application drivers and synchronization before deploying to a board.

## Slave maps and exchanges

| ID | Topic | Source | What to check |
| --- | --- | --- | --- |
| `01` | [Temperature registers](01_minimal_registers/README.en.md) | [minimal_registers_pc.cpp](01_minimal_registers/PC/minimal_registers_pc.cpp) | FC06 → FC03 returns 250 |
| `02` | [Numbers, strings and a structure](02_datatypes/README.en.md) | [datatypes_pc.cpp](02_datatypes/PC/datatypes_pc.cpp) | Pressure reads back as 1200 |
| `03` | [Access levels](03_access_control/README.en.md) | [access_control_pc.cpp](03_access_control/PC/access_control_pc.cpp) | Write before and after authorization, then expire access |
| `04` | [Callbacks](04_callbacks/README.en.md) | [callbacks_pc.cpp](04_callbacks/PC/callbacks_pc.cpp) | Accept a valid setpoint and reject an invalid one |
| `05` | [Strings](05_strings/README.en.md) | [strings_pc.cpp](05_strings/PC/strings_pc.cpp) | Direct name storage and a callback label |
| `06` | [Bits and masks](06_coils_bits/README.en.md) | [coils_bits_pc.cpp](06_coils_bits/PC/coils_bits_pc.cpp) | FC01, FC02, guarded writes, mask 0x35 |
| `08` | [RTU stream](08_rx_buffer_pipeline/README.en.md) | [rx_buffer_pipeline_pc.cpp](08_rx_buffer_pipeline/PC/rx_buffer_pipeline_pc.cpp) | Partial frame, bad CRC, wrong address and ring wrap |
| `09` | [Custom functions](09_custom_function_codes/README.en.md) | [custom_functions.c](09_custom_function_codes/template/custom_functions.c) | Executable test of the FC65 template and an FC20 subset |
| `12` | [Static map](12_static_map/README.en.md) | [main.c](12_static_map/main.c) | C core linked with C++11 tables |
| `14` | [X-macros](14_xmacro/README.en.md) | [main.c](14_xmacro/main.c) | One list for fields and rules, address 65535 |

## Structures, arrays and generation

| ID | Topic | Source | What to check |
| --- | --- | --- | --- |
| `15` | [README map](15_channel_map/README.en.md) | [main.c](15_channel_map/main.c) | Three channels, two limits, an array slice and four address spaces |
| `07` | [Callback-based records](07_struct_array_callbacks/README.en.md) | [structure_array_callbacks_pc.cpp](07_struct_array_callbacks/PC/structure_array_callbacks_pc.cpp) | Partial humidity write, base address 300 and offset 7 |
| `fields` | [Field arrays](../tests/core/test_field_arrays.c) | [test_field_arrays.c](../tests/core/test_field_arrays.c) | Compare with explicit rows, slices and address 65535 |
| `bits` | [Repeated rules](../tests/core/test_bit_fields_and_repeated_rules.c) | [test_bit_fields_and_repeated_rules.c](../tests/core/test_bit_fields_and_repeated_rules.c) | Bit fields, access, validation, post-write handling and broadcast |
| `types` | [Custom type](../tests/core/test_user_field_arrays.c) | [test_user_field_arrays.c](../tests/core/test_user_field_arrays.c) | One native structure, four- and five-register wire formats |
| `10-minimal` | [Generated C map](10_project_generator/README.en.md) | [main.c](10_project_generator/minimal/main.c) | Initialize and exercise a simple generated map |
| `10-structured` | [Generated C++ map](10_project_generator/README.en.md) | [main.cpp](10_project_generator/structured/main.cpp) | Sensor ID, temperature, humidity and pulse count |

## Master, scheduling and coexistence

| ID | Topic | Source | What to check |
| --- | --- | --- | --- |
| `11` | [Two lines](11_master_integration/README.en.md) | [main.c](11_master_integration/main.c) | Shared profile, two devices, partial and whole-group publication |
| `11-async` | [Async queue](11_master_integration/README.en.md) | [async_line.c](11_master_integration/async_line.c) | Full queue, cancellation, deadline and recovery |
| `13` | [Publishing 15 fields](13_master_fields/README.en.md) | [main.c](13_master_fields/main.c) | FC03 at 999, one publication when the lock becomes available |
| `master` | [Single request](../tests/core/test_master.c) | [test_master.c](../tests/core/test_master.c) | RTU, TCP, timeout, cancellation and exceptions |
| `groups` | [Field groups](../tests/core/test_master_groups.c) | [test_master_groups.c](../tests/core/test_master_groups.c) | Live pointers, mutexes and wire conversion |
| `poll` | [Scheduler](../tests/core/test_master_services.c) | [test_master_services.c](../tests/core/test_master_services.c) | Reconnect, scheduling and discovery |
| `coexist` | [Master and Slave](../tests/core/test_master_coexist.c) | [test_master_coexist.c](../tests/core/test_master_coexist.c) | Concurrent roles, RTU/TCP and a Busy response |

## Transport, synchronization and additional programs

| ID | Topic | Source | What to check |
| --- | --- | --- | --- |
| `framer` | [MBAP framing](../tests/core/test_tcp_framer.c) | [test_tcp_framer.c](../tests/core/test_tcp_framer.c) | TCP frame boundaries |
| `tcp` | [TCP accumulator](reference/README.en.md) | [test_reference_integration.c](../tests/core/test_reference_integration.c) | Fragments, bad lengths and a complete request |
| `sync` | [Data locking](reference/README.en.md) | [test_sync_patterns.c](../tests/core/test_sync_patterns.c) | Shared storage lock and snapshot |
| `pc-multi_instance` | [Two instances](pc/README.en.md) | [multi_instance_pc.cpp](pc/multi_instance_pc.cpp) | A shared register and separate contexts |
| `pc-minimal_datatypes` | [Mixed map](pc/README.en.md) | [minimal_datatypes_pc.cpp](pc/minimal_datatypes_pc.cpp) | Data types, access, strings and callbacks |
| `pc-structure_array_callbacks` | [Channel array](pc/README.en.md) | [structure_array_callbacks_pc.cpp](pc/structure_array_callbacks_pc.cpp) | Read two records and update part of one |

## Boards and integration templates

Examples 01–07 have three board variants in addition to the PC program. Each link opens the actual sketch or source file. Keep its supporting files and check project settings. Board runs for this revision are pending.

| Example | Arduino AVR | Arduino STM32 | Bare-metal STM32 |
| --- | --- | --- | --- |
| 01 | [Arduino_AVR.ino](01_minimal_registers/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](01_minimal_registers/Arduino_STM32/Arduino_STM32.ino) | [minimal_registers_stm32.c](01_minimal_registers/STM32_bare_metal/minimal_registers_stm32.c) |
| 02 | [Arduino_AVR.ino](02_datatypes/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](02_datatypes/Arduino_STM32/Arduino_STM32.ino) | [datatypes_stm32.c](02_datatypes/STM32_bare_metal/datatypes_stm32.c) |
| 03 | [Arduino_AVR.ino](03_access_control/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](03_access_control/Arduino_STM32/Arduino_STM32.ino) | [access_control_stm32.c](03_access_control/STM32_bare_metal/access_control_stm32.c) |
| 04 | [Arduino_AVR.ino](04_callbacks/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](04_callbacks/Arduino_STM32/Arduino_STM32.ino) | [callbacks_stm32.c](04_callbacks/STM32_bare_metal/callbacks_stm32.c) |
| 05 | [Arduino_AVR.ino](05_strings/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](05_strings/Arduino_STM32/Arduino_STM32.ino) | [strings_stm32.c](05_strings/STM32_bare_metal/strings_stm32.c) |
| 06 | [Arduino_AVR.ino](06_coils_bits/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](06_coils_bits/Arduino_STM32/Arduino_STM32.ino) | [coils_bits_stm32.c](06_coils_bits/STM32_bare_metal/coils_bits_stm32.c) |
| 07 | [Arduino_AVR.ino](07_struct_array_callbacks/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](07_struct_array_callbacks/Arduino_STM32/Arduino_STM32.ino) | [structure_array_callbacks_stm32.c](07_struct_array_callbacks/STM32_bare_metal/structure_array_callbacks_stm32.c) |

- [Arduino](arduino/README.en.md) — two separate sketches and an [STM32 compile check](arduino/stm32_compile_smoke/stm32_compile_smoke.ino). Check the NeoSWSerial dependency for AVR.
- [MCU skeleton](mcu/mcu_example.c) · [Build profiles](profiles/README.en.md) · [FreeRTOS mutex](reference/mb_freertos_mutex.c) · [Range locking](reference/mb_range_mutex.c).
- [FreeRTOS executor](11_master_integration/freertos_line.c) · [Separate Master and Slave lines](11_master_integration/coexist.c) · [FC03 device read](11_master_integration/rid_single.c) · [TCP receive](11_master_integration/tcp_receive.c).
- [FC65 in C](09_custom_function_codes/custom_function_codes.c) · [FC65 in C++](09_custom_function_codes/custom_function_codes.cpp) · [FC20 and FC65 template](09_custom_function_codes/template/custom_functions.h).
- [Verification scope](../docs/en/technical/measurements.md) · [Full file inventory](inventory.csv) · [Library overview](../README.md#english).
