# Master request groups

[Русский](../ru/master-groups.md)

A group describes the fields of one device and builds the Modbus requests needed to transfer them.
Use the [line executor](master-executor.md) to arbitrate access when several jobs share a line.
Use the [poller](master-poll.md) to schedule recurring jobs. The application connects these layers
and selects an endpoint for each group run.

## Readable groups and one profile on several lines

```c
typedef struct { uint16_t value, status; } SensorData;
static MB_MASTER_TABLE(MbMasterField, fields) = {
    MREG_MEMBER(0, MB_TYPE_UINT16, SensorData, value),
    MREG_MEMBER(1, MB_TYPE_UINT16, SensorData, status)
};
static MB_MASTER_TABLE(MbMasterGroup, groups) = {
    { fields, 2, 3, 125, MB_GROUP_PUBLISH_RESPONSE }
};
static MB_MASTER_TABLE_PRE MbMasterProfile profile MB_MASTER_TABLE_POST = { groups, 1 };
```

The addresses are examples. `MbMasterDevice.data` points to the device’s `SensorData`. `data_size`
specifies the object size. `MREG_MEMBER` computes the offset of a named field at compile time. All
instances can share one immutable profile, including its code and remote address table.

Use `MREG(address, type, pointer)` for direct binding. Use `MREG_SOURCE` for an immutable write source.
This entry is invalid for a read group. `MREG_F` adds flags, such as `MB_FIELD_BREAK` to start a
separate request. `MREG_HANDLER` specifies a source callback, a check and an apply callback.
`MREG_FIELD_A` and `_FROM` expand array fields into direct pointers. `MBIT`, `MBIT_MEMBER`,
`MBIT_FIELD_A` and `_FROM` operate on individual one-byte `bool`/`uint8_t` values. For a mask stored in
a wider word, use a handler of type `MB_TYPE_UINT8` and protect the entire application word.

`MREG_BYTES` describes raw bytes with an explicit capacity and two bytes per register. No conversion
takes place. It adds no terminating zero and does not change the text encoding. The pointer refers to a
writable one-byte element. For constant write sources, use `MREG_MEMBER_SOURCE`, `MBIT_SOURCE`,
`MBIT_MEMBER_SOURCE` or `MREG_BYTES_SOURCE`. Like `MREG_SOURCE`, these are rejected when preparing a
read group. Ordinary destinations must allow assignment. Bit fields are checked for `bool`/`uint8_t`
type. Exact type checking is available in C++11, C11 and GCC C99. On other C99 compilers without this
facility, the macros check size and writability. Verify the native type in the application. `MREG_SKIP`
explicitly permits reading and discarding a range. Writes cannot use this entry. Use `MB_TABLE_REPEAT`
for custom repeated descriptors.

First call `mbMasterGroupPrepare`. It checks up to 256 ordered entries, writes the plan into the
external `MbMasterGroupPart` array and reports `workspace_size`. An array of `field_count` parts always
has enough slots. The catalog supplies the native size of a custom type separately from its Modbus
width. A request boundary cannot split a typed field. Preparation rejects a field that is too wide. For
large skipped or byte ranges, supply several entries of permitted size.

`max_quantity=0` selects the protocol limit. A nonzero value can lower it. The builder combines adjacent
fields up to this limit. A gap starts a separate request. Reduce `max_quantity` further if necessary to
fit the available TX/RX buffers. Startup checks actual buffer capacity and rejects an oversized plan
before transmission. It does not silently rebuild the plan. Preparation rejects overlaps, out-of-order
entries and ranges extending beyond `65535`. For writes, `function=5/6` selects a single or multiple
function according to the part size. `15/16` forces the multiple form even for one element.

For example, an RTU FC03 part with two registers needs 8 TX bytes for the request and 9 RX bytes
for a successful reply, including the unit address and CRC. These are frame capacities. Read
publication also needs the separate native-value workspace reported by preparation. On TCP,
the transport supplies the complete RX frame and keeps it valid until the Master releases it.

Zero-initialize `MbMasterGroupRun` before first use. `mbMasterGroupBegin` binds the plan, device,
selected path, workspace and expected version. `mbMasterGroupStartNext` starts one part.
`mbMasterGroupPoll` handles the result and publication. `MB_GROUP_MORE` means the next part is ready.
More work remains in the group. `MB_GROUP_DONE` indicates completion of the whole group.

## Writes through pointers and data protection

The application supplies `try_lock` and `unlock`. Provide both callbacks or omit both. Without them, the
application must serialize access. All producers and readers of the protected fields must use the same
mutex.

Before each request, the group tries to acquire the lock without waiting. It checks the version, reads
the fields or callbacks, builds the current TX and releases the lock. It releases an acquired lock on
every failure path. Transmission and the wait for a reply take place outside the lock. If the mutex is
busy, preparation resumes on a later service call. The group deadline bounds this wait. Slave Busy and
WriteGuard mechanisms do not replace this lock.

A group write needs zero bytes of group workspace. It uses the active operation’s TX and one `MbValue`
for the current conversion. The library does not capture an immutable snapshot of all fields. The second
request can therefore use a new value even if the first request transmitted the old one. Once built, TX
is unaffected by subsequent source field changes.

Source and check callbacks run under the lock. Keep them short and do not reacquire the same
nonrecursive mutex. A check can reject a part before its frame is transmitted. Completed parts are not
rolled back. The first failure stops the group. For immutable commands, the application can point to its
own command object. The library does not require such an object.

## Reads, callbacks and group results

`MB_GROUP_PUBLISH_RESPONSE` requires an external buffer large enough for the largest portion published
at once. `MB_GROUP_PUBLISH_COMPLETE` requires a buffer for the entire group. The workspace holds native
values temporarily. Plan preparation reports its size. Keep the buffer separate from TX/RX, destinations
and workspaces used by other active runs.

The core checks and converts the complete reply before publication. `check` callbacks must leave
published data unchanged. The run then acquires the lock, checks the selected binding’s version (default
`device.version`), applies the data and releases the lock. With `MB_FEATURE_MASTER_PUBLISH_HOOK`
enabled, it calls `publish_hook` before unlocking so that metadata can be updated consistently. A
version mismatch produces `MB_GROUP_STALE`. Update the version together with its settings under the same
lock. Keep the objects, pointers and plan valid and unchanged until accepted work finishes. During
reads, `check` runs outside the publication lock. Keep settings read by this callback immutable or
access them under appropriate synchronization. Checking the version after conversion cannot prevent a
settings read race. During writes, `get` and `check` already run under the data lock. A callback shared
by reads and writes must not reacquire that nonrecursive mutex.

`apply` callbacks run under the lock and cannot report failure. Do not start blocking operations or
re-enter the same context from these callbacks. The `published` and `completed` notifications run
outside the lock. A notification pointer is valid only during the call. Copy any information you need
afterward.

If the second reply fails, per-reply publication retains the first published part. Whole-group
publication keeps all previous data intact in that case. Consistency applies to readers using the same
locking protocol. Remote measurements can have been taken at different times.

`MbMasterGroupResult` reports the path, version, completed parts, published entries, failed part, unsent
remainder and last operation result. `published` counts only applied fields and excludes `MREG_SKIP`
entries. If the core rejects the start of a part, the group returns `MB_GROUP_INVALID`. `start_status`
retains the core’s failure code and is available in the completion notification. `MB_MASTER_RECONNECT`
means that the next start needs a new TCP connection with a new generation. The owner decides whether to
continue, taking completed parts into account. Retrying the entire write group resends those parts. If
no start was rejected, this field is `MB_MASTER_OK`. The saved group result has `operation.pdu=NULL`. It
does not expose a pointer to a released reply. For a broadcast, the last result has
`MB_MASTER_UNCONFIRMED`. It cannot confirm execution by every device.

## Static group plan

Enable `MB_FEATURE_MASTER_STATIC_PLANS` to use a static plan. `MB_MASTER_DISABLE_PLAN_BUILDER`
separately removes the ordinary builder. The latter option requires static plans. Both options require
groups.

```c
static MB_MASTER_TABLE(MbMasterField, fields) = {
    MREG_MEMBER(999, MB_TYPE_INT16, DeviceData, measurement),
    MREG_MEMBER(1000, MB_TYPE_INT16, DeviceData, status)
};
MB_MASTER_DEFINE_GROUP_PLAN(measurements, fields, 3, 0, MB_GROUP_PUBLISH_RESPONSE);

/* At setup, before the first run: */
MB_MASTER_PREPARE_PLAN(measurements);
/* External workspace size: MB_MASTER_PLAN_WORKSPACE(measurements). */
/* Start: MB_MASTER_BEGIN_PLAN(measurements, &run, &device, &endpoint,
 *                              workspace, capacity, version, now_us, timeout_us). */
```

The named fields are examples rather than a RID device map. Check the return codes from preparation and
startup. For an existing group descriptor, use `MB_MASTER_DEFINE_PLAN(name, group, capacity)`, where
`capacity` is the number of part slots available to the ordinary builder. One slot per table entry is
normally sufficient.

With C++11 and static tables, the macro computes the parts and workspace size at compile time. Use the
same addresses and field list for both paths. The checks cover order, overlap, function and device
limits, the upper address bound of 65535, type sizes, skips and gaps. The parts and plan remain
constant. No C++ startup initialization is needed. In this configuration, `MB_MASTER_TABLE` selects
`constexpr` automatically. Manually created tables require `constexpr`.

With C99 or `MB_MASTER_TABLE_IN_RAM`, the same definition uses the ordinary builder and an external
static part array with one slot per field. Preparation occurs on an explicit `MB_MASTER_PREPARE_PLAN`
call. If the builder is disabled, this form produces a compilation error. The core remains C99. Define a
static plan in a C++11 file and call it from C through `MB_MASTER_DECLARE_PLAN(name)` and the same call
macros.

Startup still checks the actual TX/RX capacities, workspace size and instance structure bounds.
Disabling the builder does not remove these checks. A static plan cannot validate every application
pointer.

On AVR, the Master table access mechanism reads the static plan and parts from PROGMEM. The ordinary
`mbMasterGroupBegin` expects its plan and parts in RAM. `mbMasterGroupBeginStatic` accepts them in the
configured Master table storage. The macros select the appropriate call. Do not pass a flash-resident
plan to the ordinary `Begin`. Keep the tables, plan, binding and profile unchanged while a group is
active.

Whole-group publication still requires workspace for the entire group. The static plan contains
descriptors, not copies of values. A pointer-based write still reads the current values when building
each subsequent frame.
