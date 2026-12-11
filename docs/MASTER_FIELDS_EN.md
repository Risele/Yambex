# Publishing fields from one Master reply

[Русский](MASTER_FIELDS_RU.md)

For one standard request that you have already prepared, enable `MB_FEATURE_MASTER_FIELDS`. It uses
`MbMasterField` to validate and publish the reply without running a request group. For a sequence of
requests, enable `MB_FEATURE_MASTER_GROUPS`. It automatically enables the same field processing. Both
paths use the same conversions.

Start with [example 13](../examples/13_master_fields/README.en.md). See the
[Master guide](MASTER_GUIDE_EN.md) for transport requirements and operation ownership.

## Minimal configuration

Include `yambex_master_fields.h` and compile `mb_master.c`. For RTU, also compile `mb_crc.c`. Compile
`mb_master_groups.c` for field processing. With groups disabled, this module omits
`mbMasterGroupPrepare`, `MbMasterGroupRun` and the code that runs a sequence of requests.

```c
#include <yambex_master_config.h>
#define MB_FEATURE_MASTER
#define MB_FEATURE_MASTER_RTU
#define MB_FEATURE_MASTER_FIELDS
#define MB_FEATURE_MASTER_ACCESS_BINDING
#define MB_FEATURE_MASTER_PUBLISH_HOOK
#define YAMBEX_MASTER_TYPES(X) X(MB_TYPE_INT16)
```

Place these definitions in `YAMBEX_MASTER_CONFIG_HEADER`. Disable unused FC individually with
`MB_MASTER_DISABLE_FCxx`. Omit `YAMBEX_MASTER_TYPES` to enable all types. Use the same configuration for
all C and C++ translation units. An empty definition enables a feature. Setting it to `=0` causes a
compilation error. Rebuild all translation units after changing the configuration.

## Processing one reply

1. Declare the table with `MB_MASTER_TABLE(MbMasterField, fields)`. Use `MREG`, `MREG_MEMBER`,
   `MREG_HANDLER`, `MBIT` and the repetition macros.
2. Call `mbMasterFieldsCheck` before starting transmission. Pass the FC, start address, quantity, device
   and a pointer to receive the required workspace size. This check does not read application values.
   The fields must cover the request in order. Use `MREG_SKIP` for permitted gaps.
3. Zero-initialize `MbMasterFieldRun`. Set the optional lock, publication hook and notification
   callback. Start the request with `mbMasterStart` or `mbMasterStartPdu`, then attach the fields with
   `mbMasterFieldsBegin`. Check the return value before handing TX to the transport. If attachment
   fails, the owner cancels the operation that the core accepted and releases its result. Do not forward
   the request automatically after this failure.
4. The owner services the transport, clock and core. `mbMasterFieldsPoll` retrieves the result of the
   accepted operation by its operation number. It does not accept a caller-supplied `MbMasterResult`.
   Give the operation one result consumer.
5. The decoder converts the entire successful reply into the workspace. It checks all fields before
   changing application data. It then releases the core result.
6. To publish, it briefly acquires the selected lock, checks the version, applies all fields, calls the
   metadata hook and releases the lock. It then calls `published` to notify the application. Calling
   `Poll` again does not reapply the reply.

The single-reply API supports FC01–04. A group write uses the same field catalog and builds each frame
while holding the lock for its source data. The application must decode replies to custom FC.

`MB_FIELDS_WAITING` means that the run is waiting for a result or for the lock. If the lock is busy, the
function returns without waiting or generating Modbus exception `06`. With `MB_FIELDS_DECODE_ERROR`,
previously published data retain their values even if the last field failed to decode. `MB_FIELDS_STALE`
indicates a version mismatch or loss of ownership of the core operation. For `MB_FIELDS_REMOTE_ERROR`,
the outcome and exception code are available in `run.outcome` and `run.exception`. Read these fields
after receiving a result. They describe the last result received.

`mbMasterFieldsCancel` cancels only publication. While the result is pending, the owner must separately
cancel, finish and release the core operation. The receive buffer is available for reuse after
conversion. To bound the wait for the lock, the owner sets a deadline and cancels publication when it
expires.

One owner services the context sequentially. Field, locking and notification callbacks must not re-enter
it. Use the device’s synchronization mechanism to forward cancellation requests from another thread to
the owner. Keep the workspace, device, table, callback contexts and destinations valid until publication
completes or is cancelled. The workspace must not overlap TX/RX, the destinations or any other active
workspace. Keep tables and pointers unchanged during the operation, including when
`MB_MASTER_TABLE_IN_RAM` is enabled.

## Lock selection and version consistency

Without a separate binding, the run uses `MbMasterDevice.try_lock`, `unlock`, `ctx` and `version`. With
`MB_FEATURE_MASTER_ACCESS_BINDING` enabled, the `run.access` fields in `MbMasterFieldRun` and
`MbMasterGroupRun` accept an `MbMasterAccessBinding`:

```c
static const MbMasterAccessBinding measurements = {
    TryMeasurements, UnlockMeasurements, &measurementGuard, &measurementVersion
};
/* Before Begin: */
run.access = &measurements;
```

Supply both lock callbacks or omit both. Attachment fails if only one callback is present. The lock
context is separate from `device.ctx`, which is still passed to the value callbacks. Keep the binding
and its contents unchanged until the run finishes. `NULL` selects the device’s lock.

The run reads the version **from the selected binding**. `access.version=NULL` disables version checking
for this binding. The binding does not inherit the device’s version. Use this setting only if the
configuration is guaranteed to remain unchanged. If measurements and parameters use different mutexes,
neither mutex protects a common version counter from writers using the other mutex. Provide a consistent
scheme, such as a separate version counter for each area, updated under that area’s lock.

For reads, the run acquires the lock only when publishing data. Conversion and `check` run outside the
lock. Protect any settings they read or make those settings immutable. Checking the version later does
not prevent a race when reading settings. For writes, the lock covers construction of one TX frame,
including `get` and `check`. The run releases the lock before UART/TCP activity and between group
requests.

If several mutexes are needed, acquire them in a fixed order. On failure, release every mutex already
acquired. If the acquire callback returns `false`, the library does not call `unlock`. Data producers
and consumers must follow the same locking rules. The owner or the group deadline limits the wait for
the lock.

## Publish hook

With `MB_FEATURE_MASTER_PUBLISH_HOOK` enabled, set `run.publish_hook` and `run.publish_ctx`. The hook
receives `MbMasterPublication`. It reports the table, starting index, entry count, applied field count,
FC, path, operation number, connection generation, expected version and reply completion time.

The order is fixed: acquire the lock, check the version, apply all fields, call `publish_hook`, release
the lock, then call `published`. The hook does not run after a conversion error, cancellation or stale
version. The hook cannot report failure. It must not wait for peripherals or acquire the same lock
again.

In `MB_GROUP_PUBLISH_RESPONSE` mode, the range covers only the current part. In
`MB_GROUP_PUBLISH_COMPLETE` mode, the range covers the entire group. The operation number and timestamp
refer to the last reply. `count` includes explicit gaps. `applied` excludes them. Reply completion time
is separate from the time of the physical measurement. The information pointer is valid only during the
call. On AVR, use `MB_MASTER_TABLE_READ` to read the descriptors even if the publication information
resides in RAM.

## Independent type list

`YAMBEX_MASTER_TYPES(X)` contains exact `MB_TYPE_*` identifiers or macros that expand to them. The
Master dispatch code includes only the listed types. FC further limits which reads and writes are
available. Numeric identifiers, the shared `MbValue` and Slave conversions remain unchanged. Select user
types from the common `YAMBEX_USER_TYPES` catalog. Each type retains separate conversion functions for
the two directions.

`MREG*` macros reject a disabled numeric type at compile time. For a descriptor built manually at run
time, preparation rejects the disabled type before transmission. Bit fields and `MREG_BYTES` are
independent of the numeric type list. A byte range has an explicit capacity. A numeric type cannot
describe an arbitrary variable-length string. Native object size and register count are checked
separately.


## Static group plan

For multiple requests, use the [request groups chapter](en/master-groups.md#static-group-plan) to choose
how to prepare the parts and when to publish their data.
