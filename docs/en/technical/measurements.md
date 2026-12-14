# Memory usage and request processing time

[Русский](../../ru/technical/measurements.md)

The Cortex-M4 figures cover Flash usage and object sizes in RAM. Request processing times were measured on a PC. Measure response latency on the communication link and stack headroom on the target device.

## Flash and RAM on Cortex-M4

All sizes are in bytes. The Flash columns show the size of code and constants after subtracting the size of an empty program with the same entry point. The other columns show the size of one object (`sizeof`). A dash means the profile does not use that object.

| Profile | Flash `-On` | Flash `-Ohz` | `MbBase` | `MbTableMap` | `MbMaster` |
| --- | ---: | ---: | ---: | ---: | ---: |
| `holding` | 17638 | 9330 | 128 | 28 | — |
| `slave` | 27102 | 14446 | 128 | 96 | — |
| `prevalidate` | 28170 | 15474 | 128 | 96 | — |
| `buffered` | 30018 | 16506 | 400 | 96 | — |
| `slave_tcp_rtu` | 28026 | 15214 | 136 | 96 | — |
| `master_rtu03` | 3630 | 2366 | — | — | 160 |
| `master_tcp03` | 2772 | 1720 | — | — | 168 |
| `master_rtu` | 4470 | 2906 | — | — | 160 |
| `master` | 4894 | 3306 | — | — | 168 |
| `groups` | 10450 | 7046 | — | — | 168 |
| `executor` | 11262 | 7782 | — | — | 168 |
| `poller` | 12654 | 8694 | — | — | 168 |
| `combined` | 42706 | 25170 | 400 | 96 | 168 |

- **Slave.** The `holding` profile supports only Holding Registers. The `slave` profile supports all four RTU data areas with the `DIRECT` write policy. The `prevalidate` and `buffered` profiles change the write policy. The `slave_tcp_rtu` profile adds TCP to `slave`.
- **Master.** The `03` suffix limits standard functions to FC03. The `master_rtu` profile supports eight standard RTU functions, and `master` adds TCP. The `groups`, `executor` and `poller` profiles successively add request groups, a job queue and periodic polling.
- **Both roles.** The `combined` profile includes `poller` and an RTU/TCP Slave with the `BUFFERED` write policy.

**Measurement conditions.** IAR ICCARM and ILINK 9.70.1.475, Arm EABI, little-endian, 32-bit pointers, `-e`, `NDEBUG`, no LTO. The linker retains selected functions with `--keep`. Flash usage includes linked DLib routines. See the [`-On`](../../measurements/iar-On.json) and [`-Ohz`](../../measurements/iar-Ohz.json) data files for profile definitions and linker results.

## Estimating RAM usage

- Two independent RTU Slave instances with the `DIRECT` policy use 2 × 128 = 256 bytes. Count the map and application data separately.
- With `BUFFERED`, the 400 bytes for `MbBase` already include the 262-byte write buffer. Count it only once.
- Each `MbHoldingRegItem` descriptor occupies 16 bytes regardless of the size of the data it points to.
- In the `poller` profile, the `MbMasterPoller` and an array of N `MbPollTask` entries use 16 + 56 × N bytes. The `MbExecutor` object uses another 64 bytes.

Add the memory required for the stack, queues, external buffers, operating system and application data to the total size of the objects you use.

## Request processing time on a PC

Each value is the median of nine runs, in microseconds per call to `mbProcessFrame`. Each run measures the average time per call. Quantity counts registers for FC06 and FC16 and bits for FC15.

| Function | Quantity | Calls per run | `DIRECT` | `PREVALIDATE` | `BUFFERED` |
| --- | ---: | ---: | ---: | ---: | ---: |
| FC06 | 1 | 200000 | 0.127 | 0.167 | 0.181 |
| FC16 | 8 | 90000 | 0.319 | 0.332 | 0.467 |
| FC16 | 123 | 12000 | 2.903 | 2.897 | 4.296 |
| FC15 | 1968 | 2500 | 7.821 | 8.098 | 7.019 |

Windows x64, GCC 15.2, C99, `-O2`. Each run starts with 600 warm-up calls. The test uses `QueryPerformanceCounter` and a mock send function, so the timings exclude transmission over the link. [Raw timing data](../../measurements/windows.csv).

## Host tests

| Environment | Coverage |
| --- | --- |
| Windows x64, GCC/G++ 15.2 | Slave and Master, both roles operating together, two independent in-memory links, C99, C11 and C++11 |
| Ubuntu x86_64, WSL2, GCC/G++ 13.3.0 | Buffered writes, frame handling and configuration combinations under ASan and UBSan |
| Ubuntu x86_64, WSL2, Clang/Clang++ 18.1.3 | C and C++ APIs, static maps, synchronization and custom functions |

## Reproducing the measurements

Run these commands from the library root with Python 3.10 or later. Replace the example path to `iccarm.exe` in the first two commands with your own. Timing measurements require Windows and GCC on `PATH`.

```text
python tests/core/measure_profiles.py --iar "C:/IAR/arm/bin/iccarm.exe" --out build/profiles
python tests/core/measure_profiles.py --iar "C:/IAR/arm/bin/iccarm.exe" --size --out build/profiles-size
python tests/core/time_write_policy.py
```

The [memory profiling script](../../../tests/core/measure_profiles.py) saves `profiles.json` in each specified directory. The [timing script](../../../tests/core/time_write_policy.py) writes the results to `build/policy-timing/samples.csv`.
