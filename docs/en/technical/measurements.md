# Memory and verified configurations

[Русский](../../ru/technical/measurements.md)

Sources: `70ec261d61d5cfb908869e4d3b577c7bcf983444`. See the [results for -On](../../measurements/iar-On.json) and [results for -Ohz](../../measurements/iar-Ohz.json) for the `src` tree digest, macros and retained functions.

## Cortex-M4 builds

IAR ICCARM and ILINK 9.70.1.475, Arm EABI, little-endian, 32-bit pointers, IAR C with extensions (`-e`), `NDEBUG`, no LTO. The target specifies a core without selecting a particular MCU. Sizes are bytes. Each Flash delta subtracts the matching empty entry point from ILINK read-only code plus constants. Allocated ELF sections cross-check the total.

| Profile | Δ Flash -On | Δ Flash -Ohz | MbBase | MbTableMap | MbMaster |
| --- | ---: | ---: | ---: | ---: | ---: |
| empty | 0 | 0 | — | — | — |
| holding | 17638 | 9330 | 128 | 28 | — |
| slave | 27102 | 14446 | 128 | 96 | — |
| prevalidate | 28170 | 15474 | 128 | 96 | — |
| buffered | 30018 | 16506 | 400 | 96 | — |
| slave_tcp_rtu | 28026 | 15214 | 136 | 96 | — |
| master_rtu03 | 3630 | 2366 | — | — | 160 |
| master_tcp03 | 2772 | 1720 | — | — | 168 |
| master_rtu | 4470 | 2906 | — | — | 160 |
| master | 4894 | 3306 | — | — | 168 |
| groups | 10450 | 7046 | — | — | 168 |
| executor | 11262 | 7782 | — | — | 168 |
| poller | 12654 | 8694 | — | — | 168 |
| combined | 42706 | 25170 | 400 | 96 | 168 |

The `holding` profile retains only Holding Registers. The `slave` profile enables all four RTU tables with direct writes. The `slave_tcp_rtu` profile adds TCP. Suffix `03` retains only FC03 among the standard Master functions. The `master` profile includes both transports and all eight standard functions. The `groups`, `executor` and `poller` rows add Master services cumulatively. The `combined` row also includes a buffered RTU/TCP Slave.

The linker retains selected entry points with `--keep`. Totals include linked DLib routines. A separate object supplies the size measurements. Static RAM in every link is zero because the application has yet to allocate any objects. The table shows their `sizeof`. It excludes stack, startup, transport, queues, OS, application data and external buffers.

Two independent direct-write RTU Slaves require 2 × 128 = 256 bytes for the instances alone. The 400 bytes in `buffered` already include the 262-byte window. Each Holding descriptor occupies 16 bytes with separate application data. In `poller`, `MbMasterPoller`, `MbPollTask` and `MbExecutor` occupy 16, 56 and 64 bytes respectively. For N tasks the poller and its task array use 16 + 56 × N bytes before queue storage and contexts.

## Test coverage and scope

| Environment | Build | Execution | Board |
| --- | --- | --- | --- |
| Windows x64, GCC/G++ 15.2 | C99, C11, C++11 | Seven Master and coexistence suites, two in-memory lines, Slave checks | No |
| Ubuntu x86_64, WSL2 | GCC/G++ 13.3.0, ASan, UBSan | Buffered writes, frame handling and the configuration matrix | No |
| Ubuntu x86_64, WSL2 | Clang/Clang++ 18.1.3 | C and C++ API, static maps, synchronization and custom functions | No |
| STM32F407, FreeRTOS and lwIP | IAR 9.30.1, Yambex 1.0.0 | Full firmware build and BIN verification against ELF, no execution | No |
| IAR Cortex-M4 | Compile and link | No execution | No |
| IAR Cortex-M4, FreeRTOS 10.3.1 | Queue adapter, IAR ARM_CM4F headers | Scheduler not run | No |
| STM32F407, 168 MHz, FreeRTOS and lwIP | Historical | 4 TCP clients, RTU Slave, RTU Master and HTTP | Yes, Yambex r8 `1ab8ef3592b24` |
| Nano ATmega328P, RTU 19 200 | Historical | 48/48 across three write policies | Yes, `707b75a174f8` |
| STM32F103C8, 72 MHz, RTU 115 200 | Historical | 60/60 across four profiles, another 3/3 on repeat | Yes, `707b75a174f8` |

Nano and STM32F103C8 results refer to Slave snapshot `src-2a4702ac4078`. On Nano a separate instrumented BUFFERED build reached zero SRAM headroom during a maximum FC15 and failed to answer the following read. Functional passes do not establish stack headroom. Repeat board tests and FreeRTOS task stack measurements for Yambex 1.0.1 are pending. The bench results below apply to r8.

On Ubuntu, the first two GCC targets passed on `ae5d017`. The GCC matrix and Clang checks passed on `8efae0f`. Both revisions have identical `src/` trees. In a full development checkout, run `make run-write-policy-buffered-sanitized run-frame-property run-sanitizer-matrix` and separately `make run-clang-portability`. Clang also compiled and partially linked the `nano_min`, `stm32_balanced` and `diagnostic_full` profiles for x86_64.

## Concurrent operation on STM32F407

The 21 October 2026 test used Yambex r8 (`1ab8ef3592b24`). The firmware allocated one `MbBase` per TCP client for four clients. Each had its own stream framer and two 260-byte buffers. One task served all four lwIP sockets. A fifth `MbBase` handled the external USART1 line at 38 400 baud, RTU 8N1.

For internal lines USART2 and USART3 the application created two `MbExecutor` objects with separate four-job FreeRTOS queues. On USART2 a single `MbMaster` read registers via FC03 and shared the line with another protocol. The device on USART3 was disabled during this run. Four TCP clients, one RTU client and one HTTP client on the host began reading at a common start signal.

| Interface | Requests | Maximum single request on the host, ms |
| --- | ---: | ---: |
| Modbus TCP | 4 × 120 | 35.47 |
| Modbus RTU | 80 | 20.02 |
| HTTP | 120 | 80.04 |

The run completed without errors. The first and last of 40 state samples were 15.72 s apart. Both internal devices had data less than 2 s old at every sample. Host times include transport and scheduling. This short run does not establish a throughput limit.

The IAR 9.30.1 map shows 299 209 bytes of Flash and 111 358 bytes of static RAM for the entire firmware. Yambex object modules built with `-Ohz` account for 12 414 bytes of Flash. The application stores state and buffers. For example, the array of four TCP clients accounts for 2 720 bytes of that RAM. Minimum observed free FreeRTOS heap was 8 320 bytes and the internal communication task had at least 896 bytes of unused stack during the test. These figures apply to this r8 build. The product source is outside the distribution.

## Host processing time

Median of nine batch means in µs per `mbProcessFrame` call with a test send callback. Windows x64, GCC 15.2, C99, `-O2`, QueryPerformanceCounter, 600 warm-up calls. Counts are per batch. These [samples](../../measurements/windows.csv) depend on host load and do not measure wire or MCU latency.

| Request | Calls | DIRECT | PREVALIDATE | BUFFERED |
| --- | ---: | ---: | ---: | ---: |
| FC06_1 | 200000 | 0.127 | 0.167 | 0.181 |
| FC16_8 | 90000 | 0.319 | 0.332 | 0.467 |
| FC16_123 | 12000 | 2.903 | 2.897 | 4.296 |
| FC15_1968 | 2500 | 7.821 | 8.098 | 7.019 |

## Reproduction

Run from the full distribution or development checkout root with Python 3.10 or later. Examples require GCC and G++. Timing requires Windows and GCC. Replace the ICCARM filename with its path. Link images, maps and JSON go to the requested directories. Timing samples go to `build/policy-timing`.

```text
python tests/core/check_release_examples.py
python tests/core/measure_profiles.py --iar iccarm.exe --out build/profiles
python tests/core/measure_profiles.py --iar iccarm.exe --size --out build/profiles-size
python tests/core/time_write_policy.py
```

See the [example checks](../../../tests/core/check_release_examples.py), [profile builder](../../../tests/core/measure_profiles.py) and [timing harness](../../../tests/core/time_write_policy.py). The development checkout also supports `python tests/core/run_master_checks.py`, `python tests/core/run_master_matrix.py` and `make run-write-policy-buffered-sanitized` in an environment with ASan and UBSan.
