# Memory and execution time

[Русский](../../ru/technical/memory-and-flash.md)

Memory use depends on the complete configuration and target build. Use the compiler to check structure
sizes. Measure stack usage and processing times at run time. Use the target device build for these
measurements.

## What uses memory

| Object | Main factors |
| --- | --- |
| `MbBase` | Enabled features, counters, request hooks, write guard and `BUFFERED` buffer. |
| `MbTableMap` | Enabled address spaces and rules. |
| `MbTableRefs` | Temporary references for map construction. The core does not retain them. |
| Descriptors and rules | Entry count, pointers, field packing and placement in flash or RAM. |
| `MbValue`, `MbBitValue` | Maximum value size and alignment. |
| Transport buffers | Supported frame sizes, transmit queue and DMA arrangement. |
| Stack | Call chain, local values, application callbacks and interrupts. |

The core does not allocate memory dynamically. External functions can still use stack or other storage.
`BUFFERED` adds a fixed buffer to each `MbBase`. See the
[staging buffer description](../write-policies.md) for the formula.

## Reducing memory requirements

Disable unused address spaces and features. Keep static tables in flash. Size `MB_LONGEST_TYPE_BYTES`
for the largest individual value. Set `MB_LONGEST_BIT_TYPE_BYTES` separately. After a change, check the
map and rebuild every module.

`MB_USE_PACKED_TABLE` packs descriptors. `MB_DISABLE_TABLE_VALIDATION` removes map validation.
`MB_STATIC_MAP_ONLY` removes the entire builder. Verify the map outside the target firmware in both
cases. The optional [C++11 header](static-map-profile.md) validates at compile time and generates an
immutable `MbTableMap`. On STM32, this object can reside in flash instead of RAM. Omitting the builder
saves code, while immutable metadata uses flash. The net change depends on the link result. Device
buffers and data keep their original sizes.

A shared request/reply buffer requires `MB_SHARED_FRAME_BUFFER`, which is incompatible at compile time
with `MB_CLEAR_INPUT_AFTER_PROCESS` and `MB_CLEAR_OUTPUT_AFTER_SEND`. Reuse one buffer only when
ownership permits it. An DMA transmission must not read storage already assigned to the next request.

## What to record when measuring

Record the source version or hash, compiler, optimization options, configuration, board and scenario. A
complete flash image usually counts `.text + .data`. Static RAM usually counts `.data + .bss`. Check how
the target linker map accounts for these sections. Record static RAM and maximum stack usage separately.

Compare complete applications under the same conditions. Link-time optimization can change code across
the application/library boundary. Do not assume that individual size differences add up to the total.

Check minimum and maximum frames, errors, multi-register types, callbacks, two interfaces and the
selected write policy. Exclude unintended logging delays from timing measurements.

See [object sizes, build profiles and bench tests](measurements.md).
