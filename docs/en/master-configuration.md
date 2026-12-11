# Master configuration and data placement

[Русский](../ru/master-configuration.md)

## Separate configuration and descriptor storage

The Master settings are in `src/yambex_master_config.h`. Create a device-specific file such as
`app_master_config.h`:

```c
#ifndef APP_MASTER_CONFIG_H
#define APP_MASTER_CONFIG_H
#include <yambex_master_config.h>
#define MB_FEATURE_MASTER
#define MB_FEATURE_MASTER_RTU
#define MB_FEATURE_MASTER_GROUPS
/* Descriptors reside in flash by default. Uncomment for RAM: */
/* #define MB_MASTER_TABLE_IN_RAM */
#endif
```

Pass `-DYAMBEX_MASTER_CONFIG_HEADER=app_master_config.h` to every C/C++ module in the library and
application, including the shared CRC and Slave modules. This selector supplements
`YAMBEX_PROJECT_CONFIG_HEADER`. The build applies the common device header first, then the Master
header, then validates the settings. Include `<yambex_master_config.h>` in the device header before
applying overrides. Master definitions in the common header still apply. When moving a definition, keep
only one copy. All Master features are disabled by default. Shared types, CRC and the independent
executor use the common configuration. Rebuild the entire library after changing either header.

By default, Master descriptors are read-only. Classic AVR-GCC uses `PROGMEM` and `memcpy_P`. ARM and
desktop builds use `const`. On ARM, configure the linker to place read-only objects in flash.
`MB_MASTER_TABLE_IN_RAM` removes `const` and `PROGMEM` from Master table declarations and selects
ordinary reads from RAM. Enable it with an empty definition, without `0` or `1`. It is independent of
the Slave setting `MB_TABLE_IN_RAM`. Use one Master descriptor storage mode throughout the build. Modify
RAM tables only when no users are active, then prepare the plans again.

By default, the AVR variant supports descriptors in the first 64 KiB of flash. Check their placement in
the linker map. Far addressing is unsupported.
[memcpy_P limit in AVR-libc](https://avrdudes.github.io/avr-libc/avr-libc-user-manual/group__avr__pgmspace.html).

```c
static MB_MASTER_TABLE(MbMasterField, sensor_fields) = {
    MREG_MEMBER(0, MB_TYPE_UINT16, SensorData, value),
    MREG_MEMBER(1, MB_TYPE_UINT16, SensorData, status)
};
static MB_MASTER_TABLE(MbMasterGroup, sensor_groups) = {
    {sensor_fields, 2, 3, 0, MB_GROUP_PUBLISH_RESPONSE}
};
static MB_MASTER_TABLE_PRE MbMasterProfile sensor_profile MB_MASTER_TABLE_POST = {
    sensor_groups, 1
};
/* plan and parts reside in RAM. Check the return status. */
int status = mbMasterGroupPrepare(&plan,
    mbMasterProfileGroup(&sensor_profile, 0), parts, parts_capacity);
```

`mbMasterProfileGroup` checks the index and returns the group descriptor address or `NULL` on error. In
default AVR mode, this is a flash address. Pass it to the preparation function without dereferencing it
directly. To read a descriptor yourself, use `MB_MASTER_TABLE_READ(local, table, index)` with a local
object of the exact type. Declare the profile object with `MB_MASTER_TABLE_PRE/POST`.

One storage mode applies to all immutable descriptors, including `MbMasterField`, `MbMasterGroup`,
`MbMasterProfile` and `MbDiscoveryProfile`. It also covers discovery profiles’ `MbMasterRequest` probe
arrays and their known address list. Declare **each** of these nested objects with the Master macros. Do
not mix RAM and PROGMEM arbitrarily in one descriptor set. Use the Master macros here.

Ordinary runtime plans and their parts reside in RAM. Static plans from `MB_MASTER_DEFINE_GROUP_PLAN`
can reside in flash, including on AVR. See the
[preparation sequence](master-groups.md#static-group-plan). `MbMaster`, `MbMasterDevice`,
`MbMasterEndpoint`, execution and discovery state, scheduler tasks, device data, callback contexts and
buffers remain in RAM. An ordinary `mbMasterStart` request also takes an object in RAM. The setting
preserves this requirement. Writable state stays out of flash.

In read, check and apply callbacks, `MbMasterField *` points to a descriptor valid only for the duration
of the call. Do not retain this pointer or use its address as a field identifier. When reading from AVR
PROGMEM, this is a local copy of one descriptor. It does not copy values for an entire group write.

For a tested example sharing a profile, see [main.c](../../examples/11_master_integration/main.c). For
lock duration and request boundaries, see the
[integration requirements](technical/integration-boundaries.md).

## Build options

| Parameter | Default | Effect |
| --- | --- | --- |
| `MB_FEATURE_MASTER` | Off | Enables the independent Master role. Requires RTU or TCP. |
| `MB_FEATURE_MASTER_RTU` | Off | Enables Master operations on a serial line. |
| `MB_FEATURE_MASTER_TCP` | Off | Accepts complete frames from an external transport adapter. |
| `MB_FEATURE_MASTER_FIELDS` | Off | Processes one reply using `MbMasterField` without running a group. |
| `MB_FEATURE_MASTER_GROUPS` | Off | Runs groups and automatically enables the common field layer. |
| `MB_FEATURE_MASTER_ACCESS_BINDING` | Off | Selects an operation lock and version source. Requires fields or groups. |
| `MB_FEATURE_MASTER_PUBLISH_HOOK` | Off | Updates metadata under the lock after applying fields. Requires fields or groups. |
| `YAMBEX_MASTER_TYPES(X)` | All types | Restricts Master numeric conversions. It does not change Slave types, bits or byte areas. |
| `MB_FEATURE_MASTER_STATIC_PLANS` | Off | Adds static plans. Requires groups. |
| `MB_MASTER_DISABLE_PLAN_BUILDER` | Off | Omits the ordinary builder. Requires groups and static plans. |
| `MB_FEATURE_MASTER_CUSTOM_FUNCTIONS` | Off | Adds validated custom requests and replies. |
| `MB_FEATURE_MASTER_STATS` | Off | Adds operation counters to MbMaster. |
| `MB_FEATURE_MASTER_POLL` | Off | Adds independent scheduling of periodic group requests. |
| `MB_FEATURE_MASTER_DISCOVERY` | Off | Checks known models through the application queue. |
| `MB_FEATURE_EXECUTOR` | Off | Services jobs for multiple protocols independently of Modbus. |
| `MB_FEATURE_EXECUTOR_FREERTOS` | Off | Connects an adapter for the OS’s static queue. |
| `MB_MASTER_DISABLE_FC01` | Off | Disables FC01 for the Master. Slave settings are independent. |
| `MB_MASTER_DISABLE_FC02` | Off | Disables FC02 for the Master. Slave settings are independent. |
| `MB_MASTER_DISABLE_FC03` | Off | Disables FC03 for the Master. Slave settings are independent. |
| `MB_MASTER_DISABLE_FC04` | Off | Disables FC04 for the Master. Slave settings are independent. |
| `MB_MASTER_DISABLE_FC05` | Off | Disables FC05 for the Master. Slave settings are independent. |
| `MB_MASTER_DISABLE_FC06` | Off | Disables FC06 for the Master. Slave settings are independent. |
| `MB_MASTER_DISABLE_FC15` | Off | Disables FC15 for the Master. Slave settings are independent. |
| `MB_MASTER_DISABLE_FC16` | Off | Disables FC16 for the Master. Slave settings are independent. |

Enable a switch with an empty definition. Enable `MB_FEATURE_MASTER` and at least one transport. Disable
individual functions with `MB_MASTER_DISABLE_FCxx`. Leave at least one standard or application function
enabled. Standalone field publication requires a read function. Groups require a standard function.
Discovery requires polling and at least one read function from FC01 through FC04.

## Build sources

| Feature | Modules in `src` |
| --- | --- |
| Master core | `mb_master.c`. For Master RTU, also compile `mb_crc.c` |
| Field processing or groups | `mb_master_groups.c`. Without `MB_FEATURE_MASTER_GROUPS`, the group executor is omitted |
| Executor | `mb_executor.c` |
| Groups through the executor | `mb_master_executor.c` |
| FreeRTOS adapter | `mb_executor_freertos.c` |
| Periodic scheduling | `mb_master_poll.c` |
| Discovery | `mb_master_discovery.c` |


With Master RTU enabled, both roles use the checksum from `mb_crc.c`. Pass identical configuration
headers to all modules when using both roles.
[Using both roles](../../examples/11_master_integration/coexist.c).

[Publishing fields from one reply](../MASTER_FIELDS_EN.md) · [Request groups](master-groups.md).
