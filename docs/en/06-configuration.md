# Configuration

[Русский](../ru/06-configuration.md)

Use one application configuration header for the whole build. Enable the features you need and rebuild
the core and application together. Tables and types must fit the selected limits.

## Separate Master settings

Select the device-specific header through `YAMBEX_MASTER_CONFIG_HEADER`. All translation units apply
this header after `YAMBEX_PROJECT_CONFIG_HEADER`. `MB_MASTER_TABLE_IN_RAM` sets Master descriptor
placement independently of `MB_TABLE_IN_RAM`.
[Master parameters, defaults and configuration example](master-configuration.md).

Enabling `MB_DISABLE_TABLE_VALIDATION` does not run `mbBuildMap` at compile time.
[Checks that remain during preparation and binding](technical/integration-boundaries.md#remaining-checks-with-mb_disable_table_validation).

## Application configuration header

```c
#ifndef APP_YAMBEX_CONFIG_H
#define APP_YAMBEX_CONFIG_H
#include <yambex_config.h>

#undef MB_LONGEST_TYPE_BYTES
#define MB_LONGEST_TYPE_BYTES 12u
#define MB_FEATURE_WRITE_GUARD

#endif
```

Pass the path to this file to every C and C++ module through `YAMBEX_PROJECT_CONFIG_HEADER`, for
example:

```text
-Iapplication -DYAMBEX_PROJECT_CONFIG_HEADER=app_yambex_config.h
```

Replace the `application` directory and header name with the paths used in your project. Select
application types separately through `YAMBEX_USER_TYPES_HEADER`. Defining a macro only in `.ino`, `.c`
or `.cpp` does not change a separately compiled core. See [build compatibility](technical/abi-model.md).

## Switches and values

Enable a switch with an empty `#define NAME` and disable it with `#undef NAME`. Do not use
`#define NAME 0` or `1` for a feature switch. Sizes, error codes and policy settings take numeric
values. You can keep a parameter in the common header when its parent feature is disabled. It has no
effect in that configuration.

<!-- YAMBEX_CONFIG_OPTIONS_BEGIN -->

## Features

In this table, “on” means the library’s default configuration defines the macro. For `MB_DISABLE_*`
macros, defining the macro disables the feature.

| Macro | Default | Purpose and requirements |
| --- | --- | --- |
| `MB_DISABLE_HOLDING_REGS` | Off | Omits Holding Registers and FC3/6/16. |
| `MB_DISABLE_INPUT_REGS` | Off | Omits Input Registers and FC4. |
| `MB_DISABLE_COILS` | Off | Omits Coils and FC1/5/15. |
| `MB_DISABLE_DISCRETE_INPUTS` | Off | Omits Discrete Inputs and FC2. |
| `MB_ENABLE_TCP` | Off | Adds Modbus TCP. RTU remains available. |
| `MB_ENABLE_MB_OVER_TCP` | Off | Reserved. Enabling this macro causes a compilation error. |
| `MB_CRC_LOOKUP_TABLE` | On | Uses a table to calculate CRC. When disabled, uses a bitwise calculation. |
| `MB_FEATURE_FRAME_READER` | Off | Adds `mbProcessFrameFromReader(...)` for an external frame read callback. |
| `MB_SHARED_FRAME_BUFFER` | Off | Permits the request and reply arrays to share a starting address. Incompatible with both buffer-clearing settings below. |
| `MB_CLEAR_INPUT_AFTER_PROCESS` | Off | Clears the contiguous input buffer after processing. Incompatible with `MB_SHARED_FRAME_BUFFER`. |
| `MB_CLEAR_OUTPUT_AFTER_SEND` | Off | Clears the output buffer before the next reply. Incompatible with `MB_SHARED_FRAME_BUFFER`. |
| `MB_DISABLE_BROADCAST` | Off | Disables processing of RTU address `0`. |
| `MB_FEATURE_BROADCAST_RANGES` | Off | Limits broadcast writes to explicitly declared ranges. |
| `MB_FEATURE_MULTI_ADDRESS` | Off | Adds local RTU addresses. The TCP Unit Identifier is not filtered. |
| `MB_FEATURE_SERVICE_STATE` | Off | Adds service states that return `0x05` or `0x06` before accessing data. |
| `MB_FEATURE_CUSTOM_FUNCTIONS` | Off | Adds a custom function table. Built-in FC1–6/15/16 cannot be overridden. |
| `MB_FEATURE_WRITE_GUARD` | Off | Adds `MbWriteGuard`. Bind a guard object and supply atomic acquisition callbacks. A competing write request receives `0x06` when the guard is held. |
| `MB_FEATURE_EXTERNAL_BUSY` | Off | Adds `mbBindBusyFlag` and `mbBindBusyReader` to block writes or all requests externally with exception `0x06`. Independent of `MB_FEATURE_SERVICE_STATE`. It does not acquire a lock. |
| `MB_TABLE_IN_RAM` | Off | Places table descriptors in RAM. Otherwise they use read-only storage. |
| `MB_USE_PACKED_TABLE` | On | Uses a compact representation for descriptors and rules. |
| `MB_EXTENDED_DESCRIPTOR_ROWS` | Off | Widens the descriptor length field. |
| `MB_DISABLE_TABLE_VALIDATION` | Off | Disables semantic table checks during map construction. |
| `MB_STATIC_MAP_ONLY` | Off | Omits the builder. Supply a map that has already been checked. The optional [C++11 method](technical/static-map-profile.md) checks it at compile time. |
| `MB_DISABLE_VALUE_VALIDATION` | Off | Omits write value validation. Do not supply value validation tables. |
| `MB_DISABLE_REG_VALIDATION_RANGE` | Off | Omits register range checks. |
| `MB_DISABLE_REG_VALIDATION_LIST` | Off | Omits list membership checks. |
| `MB_DISABLE_REG_VALIDATION_MASK` | Off | Omits bit-mask checks for registers. |
| `MB_DISABLE_REG_VALIDATION_USER` | Off | Omits custom register checks. |
| `MB_DISABLE_COIL_VALIDATION_VALUE` | Off | Omits simple Coil validation callbacks. |
| `MB_DISABLE_COIL_VALIDATION_USER` | Off | Omits Coil validation callbacks with extended context. |
| `MB_DISABLE_COIL_VALIDATION_MASK` | Off | Omits mask validation for Coils. |
| `MB_EXPECT_BIG_ENDIAN` | Off | Expects the most significant byte first in CPU memory. Otherwise expects the least significant byte first. |
| `MB_8BIT_IN_HIGH_BYTE` | Off | Places an 8-bit value in the high byte of a register. Otherwise uses the low byte. |
| `MB_STRING_SWAP_BYTES_IN_WORDS` | Off | Swaps the two bytes of each string word. |
| `MB_LOG_ENABLE` | Off | Enables logging. The application implements `MB_LogRecord(...)`. |
| `MB_LOG_COMPACT_NAMES` | Off | Uses short log codes. See [reference](technical/compact-log-names.md). |
| `MB_FEATURE_STATS` | On | Stores counters in `MbBase`. |
| `MB_FEATURE_STATS_PER_FC` | Off | Adds per-function counters. Requires `MB_FEATURE_STATS`. |
| `MB_FEATURE_ACCESS_CONTROL` | On | Provides independent read and write access levels. |
| `MB_ACCESS_DENY_WRITE_IGNORE` | Off | Skips denied writes without changing the affected data or returning an exception. |
| `MB_DISABLE_READ_ACCESS_SPECIFIER` | Off | Omits the separate read level argument from rule macros. |
| `MB_FEATURE_ACCESS_TIMEOUT` | On | Enables access-level timers. Requires `MB_FEATURE_ACCESS_CONTROL`. |
| `MB_ACCESS_TIMEOUT_AUTO_REFRESH_ON_READ` | On when timers are enabled | A successful read refreshes the read timer. |
| `MB_ACCESS_TIMEOUT_AUTO_REFRESH_ON_WRITE` | On when timers are enabled | A successful write refreshes the write timer. |
| `MB_ACCESS_TIMEOUT_EXPIRE_STEP_DOWN` | Off | On expiry, lowers the level by one step instead of resetting it to zero. |
| `MB_FEATURE_HOLES` | On | Permits gaps in the address map. |
| `MB_HOLES_WRITE_IGNORE` | Off | Skips unmapped addresses on writes. Requires `MB_FEATURE_HOLES`. |
| `MB_FEATURE_FULL_ACCESS_POLICY` | On | Enables the `write_full` full-write flag. |
| `MB_FULL_WRITE_SKIP_PARTIAL` | Off | Skips a partial write to a `write_full` item without returning an exception. |
| `MB_FEATURE_REG_CALLBACKS` | On | Enables register getters and setters. |
| `MB_FEATURE_BIT_CALLBACKS` | On | Enables bit getters and setters. |
| `MB_FEATURE_REQUEST_HOOKS` | On | Enables pre-request and post-request hooks. |
| `MB_FEATURE_POST_WRITE_HOOKS` | Off | Enables range-based post-write handlers. |

## Parameters with values

| Setting | Purpose | Allowed values |
| --- | --- | --- |
| `MB_MAX_REGS_PER_REQ` | Registers per read request | `1..125`. |
| `MB_MAX_WRITE_REGS_PER_REQ` | Registers per FC16 | `1..123`, up to `MB_MAX_REGS_PER_REQ`. |
| `MB_LONGEST_TYPE_BYTES` | Working size for one register value | At least `2` and large enough for the largest value used. Default `8u`. |
| `MB_LONGEST_BIT_TYPE_BYTES` | Largest bit scalar | `1`, `2`, `4` or `8`. Default `8u`. |
| `MB_WRITE_POLICY` | Write policy | `MB_WRITE_POLICY_DIRECT` (default), `MB_WRITE_POLICY_PREVALIDATE` or `MB_WRITE_POLICY_BUFFERED`. |
| `MB_ADDRESS_LIST_SIZE` | Number of additional RTU addresses | `1..32` when the address list is enabled. |
| `MB_LOG_LEVEL_MAX` | Log verbosity | `1..6` when logging is enabled. |
| `MB_ACCESS_LEVEL_MAX` | Highest ordinary access level | `1..14`. `15` prohibits writes. |
| `MB_ACCESS_LEVEL_TIMEOUT_COUNTERS` | Number of access-level duration entries | `1` through `MB_ACCESS_LEVEL_MAX + 1`. Higher levels can use the last duration. |
| `MB_ACCESS_DENY_READ_EXC_CODE` | Read access denial | `0x02` or `0x03`. |
| `MB_ACCESS_DENY_WRITE_EXC_CODE` | Write access denial | `0x02` or `0x03`. |
| `MB_ACCESS_DENY_READ_CONST_WORD` | Substitute word for denied reads | If undefined, a denied read returns an exception. |
| `MB_HOLES_READ_FILL_WORD` | Fill word for reads across gaps | Used with `MB_FEATURE_HOLES`. |
| `MB_SETTER_VALIDATION_ERROR_CODE` | Unspecified setter or validation error | `0x03` or `0x04`. Default `0x03`. |
| `MB_GETTER_ERROR_EXC_CODE` | Getter failure | `0x03` or `0x04`. Default `0x04`. |
| `MB_POST_HANDLERS_MAX` | Number of post-write handlers | `1..64`. Default `8u`. |
| `MB_STRING_PAD_CHAR` | Padding for string reads | One byte. Default `0x00`. |

`MB_ACCESS_TIMEOUT_INFINITE` is a public constant with value `0u`. Do not redefine it.

### Byte-order aliases

Explicitly suffixed names retain their meanings. Redefine short names in the common header only within
the corresponding underlying type.

| Setting | Default | Allowed values |
| --- | --- | --- |
| `MB_TYPE_UINT32` | `MB_TYPE_UINT32_ABCD` | `MB_TYPE_UINT32_ABCD`, `MB_TYPE_UINT32_BADC`, `MB_TYPE_UINT32_CDAB`, `MB_TYPE_UINT32_DCBA` |
| `MB_TYPE_INT32` | `MB_TYPE_INT32_ABCD` | `MB_TYPE_INT32_ABCD`, `MB_TYPE_INT32_BADC`, `MB_TYPE_INT32_CDAB`, `MB_TYPE_INT32_DCBA` |
| `MB_TYPE_FLOAT` | `MB_TYPE_FLOAT_ABCD` | `MB_TYPE_FLOAT_ABCD`, `MB_TYPE_FLOAT_BADC`, `MB_TYPE_FLOAT_CDAB`, `MB_TYPE_FLOAT_DCBA` |
| `MB_TYPE_UINT64` | `MB_TYPE_UINT64_ABCDEFGH` | `MB_TYPE_UINT64_ABCDEFGH`, `MB_TYPE_UINT64_BADCFEHG`, `MB_TYPE_UINT64_GHEFCDAB`, `MB_TYPE_UINT64_HGFEDCBA` |
| `MB_TYPE_INT64` | `MB_TYPE_INT64_ABCDEFGH` | `MB_TYPE_INT64_ABCDEFGH`, `MB_TYPE_INT64_BADCFEHG`, `MB_TYPE_INT64_GHEFCDAB`, `MB_TYPE_INT64_HGFEDCBA` |

<!-- YAMBEX_CONFIG_OPTIONS_END -->

## Master and executor

In the common configuration, `MB_FEATURE_EXECUTOR` enables the queue executor.
`MB_FEATURE_EXECUTOR_FREERTOS` enables the static FreeRTOS queue adapter and requires the executor. Both
switches are off by default. [Connecting the queue](master-executor.md).

See [Master configuration](master-configuration.md) for `YAMBEX_MASTER_CONFIG_HEADER`,
`MB_FEATURE_MASTER`, `MB_MASTER_TABLE_IN_RAM` and additional module settings.

## Choosing a write policy

`MB_WRITE_POLICY` specifies the write order within one request. For `MB_WRITE_POLICY_BUFFERED`,
`MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES` sets the Coil buffer capacity in bytes (246–65535). See the
[write policy guide](write-policies.md) for capacity calculations, the default and data state on
failure.

## Size and storage

For a scalar array, size working storage for one element. A string or application value must fit
entirely in `MB_LONGEST_TYPE_BYTES`, including its native representation. Map validation rejects a type
that is too wide. Disabling validation does not make that type valid.

`MB_TABLE_IN_RAM` controls table descriptors. It does not move the data referenced by their pointers. By
default, Slave table descriptors are read-only. On AVR, the library uses `PROGMEM` and `MB_TABLE_READ`.
Store writable values in writable memory. `MB_USE_PACKED_TABLE` packs descriptor fields. The actual
savings depend on alignment and the target build.

Size the `mbInit(...)` reply buffer for the device’s replies, up to 256 bytes for RTU or 260 for TCP.
Initialization accepts a minimum of 12 bytes. A shared request/reply buffer requires
`MB_SHARED_FRAME_BUFFER` and both clear options disabled. Partial overlap is always invalid.

## Addresses, broadcast writes and service state

Set the RTU address with `mbInit(...)` or `mbSetAddress(...)` in the range `1..247`. A zero in an
additional-address slot means the slot is unused. Duplicate addresses are rejected. The core accepts a
TCP Unit Identifier without applying this filter.

With `MB_FEATURE_BROADCAST_RANGES`, a broadcast write must lie entirely within the ranges permitted by
`MbBroadcastRegRule` / `MbBroadcastBitRule`. If an area has no such table, broadcast writes to that area
are prohibited. The core sends no reply to RTU address `0`, including on failure.

`MB_FEATURE_SERVICE_STATE` adds `MB_SERVICE_STATE_NORMAL`, `MB_SERVICE_STATE_BUSY` and
`MB_SERVICE_STATE_ACKNOWLEDGE`. Set the state with `mbSetServiceState(...)`. The core checks it after
write admission and the pre-request hook, before data access.

## Table and value validation

`MB_DISABLE_TABLE_VALIDATION` disables semantic map validation during construction. Other settings
control write value checks. Do not retain disabled rule types in an active map. With table validation
enabled, the builder rejects the map. With it disabled, encountering an unsupported rule rejects the
write. With `MB_DISABLE_VALUE_VALIDATION`, do not supply value validation tables.

If register or bit callbacks are disabled, the corresponding callback descriptor forms do not compile.
Direct pointers remain available. Disabling a category removes its function codes. The descriptor macros
remain available so that profiles can share map source.

## Checking a build profile

Check that all modules use the same settings, that types fit and that the map is valid. Then measure the
size of the complete application on the target. Check project options and the linker map for the
selected platform. [Profile examples](../../examples/profiles/README.en.md).
