# Integration model

[Русский](../ru/02-integration-model.md)

The application owns the transport, memory and call schedule. The core parses requests and builds
replies. Use one `MbBase` per independently serviced request stream.

## Lifecycle

1. Select a common configuration for all translation units.
2. Declare the data and the sorted descriptor and rule tables.
3. Allocate `MbBase`, `MbTableMap` and a reply buffer with storage that lasts throughout use.
4. Call `mbInit(...)` and check the result.
5. Prepare a temporary `MbTableRefs`, attach the tables, call `mbBuildAndBindMap(...)` and check the
   result.
6. Before receiving frames, install any required request hooks, shared write guard and custom functions.
7. Pass one complete frame at a time to `mbProcessFrame(...)`.

If initialization or map preparation fails, do not start processing requests. Keep the map, tables,
values, contexts and buffers valid throughout use. `MbTableRefs` can be local. It is no longer needed
after map construction.

A typical build uses `yambex.c`, `mb_frame.c`, `mb_map.c`, `mb_bit_pipeline.c`, `mb_register_pipeline.c`
and `mb_access.c`. See the [Slave quick start](01-quick-start.md) for the module list and build command.
For static profile contents, see the [profile description](technical/static-map-profile.md).

For the pre-request range descriptor and an example that locks several groups, see
[`mbDescribeRequestAccess`](technical/request-access.md). Also follow the
[requirements for short sends and shared buffers](technical/integration-boundaries.md#sending-while-holding-a-mutex).

## Where to define the application map

Use `modbus_map.c/.h` for the tables and the map builder, `modbus_transport.c/.h` for receive and send
code, and a shared configuration header. In C++, use `.cpp` for tables that require constant-expression
checks. Compile implementation files separately. Do not include them through `#include`.

The map function can take `MbBase*`, fill a local `MbTableRefs` and build a persistent `MbTableMap`. For
several ports sharing one map, call `mbBuildMap(...)` once, then bind it to each port using
`mbBindMap(...)`. Keep the map unchanged after request processing starts.

## Reception and buffers

The RTU transport detects frame boundaries on its line and passes the complete frame, including the CRC.
The TCP transport accumulates bytes according to the MBAP length. One socket read can return a partial
frame or several frames. See [mb_tcp_accumulator.h](../../examples/reference/mb_tcp_accumulator.h) for
an example of frame assembly.

Keep the input frame available and unchanged until the core returns. With `MB_FEATURE_FRAME_READER`, use
`mbProcessFrameFromReader(...)` for a ring or segmented buffer. Keep the source stable and prevent the
output buffer from overwriting it. The core cannot detect overlap between the reply and memory hidden
behind a read callback.

### One contiguous buffer for the request and reply

Enable `MB_SHARED_FRAME_BUFFER` in all translation units. Pass the same array start address to
`mbInit(...)` and `mbProcessFrame(...)`. The input frame length must fit within the output buffer
capacity.

Combining this setting with `MB_CLEAR_INPUT_AFTER_PROCESS` or `MB_CLEAR_OUTPUT_AFTER_SEND` causes a
compile-time error. Without `MB_SHARED_FRAME_BUFFER`, identical buffer addresses produce
`MB_PROCESS_INVALID_ARGUMENT` before processing. Partial overlap is always invalid. Adjacent
nonoverlapping arrays are valid.

The core can replace the request with its reply. A custom function handler must finish reading before
`mbCustomResponseBegin(...)`. After reply construction starts, the handler cannot read the request. The
frame read-callback mode requires a separate stable source.

`MB_CLEAR_INPUT_AFTER_PROCESS` clears the contiguous input buffer after processing.
`MB_CLEAR_OUTPUT_AFTER_SEND` clears the output buffer before preparing the next reply. Neither option
controls DMA completion.

## Sending and interpreting the result

```c
static MbSendStatus send_response(const uint8_t* data,
                                  uint16_t length,
                                  void* send_ctx);
```

The transport supplies `send_ctx`. The callback returns `MB_SEND_OK` when it accepts the entire reply
and assumes responsibility for transmission. It returns `MB_SEND_FAILED` on failure. The core neither
retries the send nor rolls back a write.

If transmission continues after return, the transport must copy the reply into its queue or retain the
buffer. A subsequent request must not modify the buffer until its release. A slow synchronous send
increases both processing time and the time the write guard is held.

`MbProcessResult` reports frame validation, operation execution and transport acceptance separately.
`application_success` differs from `send_status`. Successful transmission of an exception reply can also
produce `MB_SEND_OK`. See the [specification](../SPECIFICATION.en.md) for field descriptions.

## Application contexts

The core passes `user_ctx` to getters and setters. It can point to the state of a specific port or
device. A direct `value_ptr` in a table always refers to the declared storage. Passing `user_ctx` does
not redirect it. Ports that share a map with identical pointers share the underlying values.

Request hooks receive their own explicitly configured contexts. These can differ from `user_ctx`. Custom
functions and post-write handlers also have their own contexts. For details and examples, see the
[context guide](../CONTEXT_GUIDE_EN.md).

## One owner per `MbBase`

Use separate instances and buffers for two UART interfaces or two TCP sessions serviced concurrently.
Multiple RTU addresses on one serial port can share an instance through `MB_FEATURE_MULTI_ADDRESS`.

Serialize all calls on a given instance. This includes frame processing, access timer updates,
statistics reads and binding changes. Deliver timer events to the owning task, or protect all concurrent
calls with the same synchronization mechanism. Locking only `mbAccessTimeoutTick(...)` leaves a race
with any unprotected request handler.

A shared map does not protect values updated by an interrupt or another task. `volatile` does not make a
group of values atomic.

## Pre-request and post-request hooks

`MB_FEATURE_REQUEST_HOOKS` enables `mbSetPreRequestHook(...)` and `mbSetPostRequestHook(...)`. The
pre-request hook returns `MB_STATUS_OK` to continue or an exception code to reject the request. The
post-request hook also runs after a pre-request rejection. Release only resources that this request
actually acquired.

A pair of hooks can hold the data mutex while the core accesses application storage through direct
pointers. A separate copy is an alternative when lock duration must be limited. The pre-request hook
runs after initial core processing and cannot guard the entire `MbBase` call. The hooks do not run for a
damaged frame, a different RTU address, an unsupported function or a failed `MbWriteGuard` acquisition.

For adapter examples, see [mb_sync_patterns.h](../../examples/reference/mb_sync_patterns.h). Each port
owns its adapter state. Two ports can use separate adapters that share one external mutex.

## Application data consistency

A write policy defines the order of work within one request. Preventing two writers from running
concurrently and reading a coherent group of values require separate synchronization.

Choose [write policy](write-policies.md) according to the data state you can accept after failure. All
group producers and request handlers must follow the same locking rules.

Under every policy, a mapped element after a permitted gap still undergoes the usual checks and
conversions. Skipping an element does not bypass rules for the next one. Failure during the apply phase
of `PREVALIDATE` does not undo earlier actions. `BUFFERED` does not replace `user_ctx` or copy arbitrary
application state.

A setter must leave data unchanged during validation, including when it detects an error. Keep the bound
map, guard object and settings used for preliminary validation unchanged throughout the request. If a
setter accesses hardware and can fail after validation, the application must handle the error and
reconcile any completed actions.

### Direct data access under a mutex

Use direct pointers to named fields in the application’s primary structures and protect the data with a
shared mutex. Tasks that update values do not require a separate Modbus data store. All producers and
consumers of protected data must follow the same access rules.

1. The polling task receives and validates a device reply without holding the shared data mutex.
2. To publish, it acquires the mutex, updates the entire coherent group of values, statuses and flags,
   then releases the mutex. Keep the mutex held between fields in the same group.
3. The Yambex pre-request hook tries to acquire that mutex without waiting. After successful
   acquisition, the core reads or modifies the primary fields through the map.
4. The post-request hook releases the mutex only if this request acquired it. If acquisition fails, a
   unicast request receives `0x06`. A broadcast request changes no data and receives no reply.

Example of binding named, read-only measurement fields:

```c
typedef struct {
    float measurement;
    uint16_t status;
} DeviceData;

static DeviceData device;

static MB_TABLE_PRE MbInputRegItem inputs[] MB_TABLE_POST = {
    IREG(110, 2, MB_TYPE_FLOAT, &device.measurement),
    IREG(114, 1, MB_TYPE_UINT16, &device.status),
};
```

The fragment shows the map bindings only. If the product must expose measurements in Holding Registers,
use `HREG` with direct pointers and deny writes through access rules. Omitting the setter does not
prevent writes through a pointer. The map should link each address to a named field, array or function.
The structure’s memory layout need not match Modbus addresses.

The adapter functions `mbExampleRequestMutexPre` and `mbExampleRequestMutexPost` are in
[mb_sync_patterns.h](../../examples/reference/mb_sync_patterns.h) and
[mb_sync_patterns.c](../../examples/reference/mb_sync_patterns.c). With `MB_FEATURE_REQUEST_HOOKS`
enabled, install them through `mbSetPreRequestHook(...)` and `mbSetPostRequestHook(...)` and check both
return values. The platform functions must implement nonblocking acquisition and release. Each `MbBase`
needs a separate `MbExampleRequestMutex` with its own `held`. The external data mutex can be shared.
Calls on one `MbBase` instance must still be serialized.

With these hooks, the mutex stays held during field access, `send_func` and post-write handlers until
the post-request hook runs. Slow synchronous transmission delays producers. If this delay is
unacceptable, make the transport accept the reply promptly into its own buffer or keep the original
reply unchanged until transmission completes. Copying a prepared reply for DMA does not duplicate the
application’s data store.

Getters, setters and completion handlers inside a protected request must neither reacquire the same
nonrecursive mutex nor wait for a task that needs it. Locking each register separately cannot provide a
coherent group read. If several mutexes are needed, establish one acquisition order and protect every
item that a permitted request can access.

`MbWriteGuard` controls admission of competing writes. The data mutex also protects reads and
publication by producer tasks. If using both mechanisms, do not acquire the same nonrecursive mutex in
the write guard and in the pre-request hook. This would acquire it twice in one request. Use separate
mechanisms in a defined order. Do not hold them while polling an external device.

If an interrupt or DMA can update the data, a task mutex alone is insufficient. Hand completed results
to a producer task that publishes them under the mutex, or provide another synchronization mechanism
that covers that path. Do not disable interrupts or task switching for the duration of a request.

### When to use a copy

Consider a snapshot if holding the mutex would exceed the allowed publication delay. First establish the
delay limit, memory cost, copy time and how to capture a coherent group. If producers do not yet use the
mutex, correct the publication protocol before considering a copy.

Disabling task switching alone does not ensure a coherent group. A producer can already have been
preempted between fields, and an interrupt or DMA can continue writing. Coordinate a copy with
publication of the entire group just as you would a direct read.

When a copy is justified, retain named fields and readable map entries. Avoid a generic `snapshot.bytes`
indexed by Modbus address if the same storage changes meaning depending on the request. All values that
one valid request can cover must be available together. A permanent data mirror requires a specific
justification and explicit update rules. `MbExampleRequestSnapshot` is an optional helper example.

### External busy state

`MB_FEATURE_EXTERNAL_BUSY` lets several instances share one application state, even when they use
different maps. The library reads the state. The application sets and clears it.

```c
/* In the common configuration: #define MB_FEATURE_EXTERNAL_BUSY */
static bool configurationBusy;

if (mbBindBusyFlag(&tcp, &configurationBusy, MB_BUSY_WRITES) != 0 ||
    mbBindBusyFlag(&rtu, &configurationBusy, MB_BUSY_WRITES) != 0) {
    app_report_initialization_error();
    return;
}
```

The application must serialize reads and writes to a plain `bool`. For concurrent tasks, supply a
state-read callback:

```c
#include <stdatomic.h> /* C11 example. */
static atomic_bool configurationBusy = ATOMIC_VAR_INIT(false);

static bool read_configuration_busy(const void* ctx)
{
    return atomic_load((const atomic_bool*)ctx);
}

/* After mbInit, check the return value of each binding call. */
if (mbBindBusyReader(&tcp, read_configuration_busy,
                     &configurationBusy, MB_BUSY_WRITES) != 0) {
    app_report_initialization_error();
    return;
}
```

In C++, the callback can call `std::atomic<bool>::load()`. For RTOS, read the state using the product’s
synchronization mechanism. Keep the callback short, free of side effects and independent of instance
binding changes. Casting a pointer to `atomic_bool`, `std::atomic<bool>` or `volatile bool` to
`const bool*` does not provide correct access.

| Scope | Requests blocked |
| --- | --- |
| `MB_BUSY_WRITES` | FC5/6/15/16 and custom functions marked `MB_CUSTOM_FUNCTION_WRITES_DATA`. Reads remain available in this state. |
| `MB_BUSY_ALL` | Every supported function, including reads and custom functions. |

The core checks the frame, CRC/MBAP, instance address and function support. It then checks external
busy, `MbWriteGuard`, the request hooks and the instance’s own `service_state` before processing the
function. Map ranges, permissions and values are still checked at their normal stages after admission. A
damaged frame or a different RTU address does not invoke the state callback. An unsupported function
retains its normal exception code.

If the state is active, a unicast request receives `0x06`. An RTU broadcast is rejected without a reply.
The core skips `MbWriteGuard` acquisition, getters, setters, pre-request and post-request hooks and
post-write handlers. The transport callback runs only to send a unicast reply. External busy takes
precedence over `service_state`. Even in the Acknowledge state it returns `0x06` without changing the
instance’s own state. When external busy clears, the normal checks resume, including any remaining
`service_state` state.

For a request within the selected scope, the core reads the state once. A later state change does not
interrupt an admitted request. This mechanism reports a service state. It does not perform an atomic
test-and-acquire operation or replace a data mutex or `MbWriteGuard`. Before starting maintenance, the
application must separately wait for admitted operations to finish according to the resource ownership
rules.

`mbBindBusyFlag(mb, NULL, scope)` or `mbBindBusyReader(mb, NULL, NULL, scope)` removes the binding. A
new binding replaces the old one. `0` indicates success. `-1` indicates an invalid instance or scope and
leaves the previous binding in effect. Pass a valid `scope` even when disabling the binding. The
application owns the flag and context. Keep them valid until the binding is removed and current
operations finish. Change a binding only while the instance is idle.

### Two ports writing shared data

Enable `MB_FEATURE_WRITE_GUARD`. After initialization, bind the same `MbWriteGuard` to both independent
`MbBase` instances:

```c
/* In the common configuration header: #define MB_FEATURE_WRITE_GUARD */
static const MbWriteGuard write_guard = {
    app_try_enter_write, app_leave_write, &app_write_lock
};

if (mbSetWriteGuard(&rtu_port, &write_guard) != 0 ||
    mbSetWriteGuard(&tcp_port, &write_guard) != 0) {
    app_report_initialization_error();
    return;
}
```

`app_try_enter_write(void* ctx)` returns nonzero only after atomically acquiring the shared lock without
waiting. If the lock is held, it returns zero. `app_leave_write(void* ctx)` releases the acquired lock.
A separate read and write of a variable, even a `volatile` variable, cannot replace an atomic operation.
Use an atomic flag, a mutex with zero wait time or a short critical section around testing and setting
the flag. Keep interrupts enabled during request processing outside the critical section.

For `FC5/6/15/16`, the core attempts to acquire the guard after validating the frame and before request
hooks and value checks. If the guard is held, the second unicast request receives
`MB_STATUS_SLAVE_DEVICE_BUSY` (`0x06`) before any data access or application request hooks. An RTU
broadcast write is rejected without a reply. A rejected request does not release another owner’s lock.
After the guard is released, a retry follows the normal processing path.

The core holds the guard through the `send_func` send callback, post-write handlers and post-request
hook. It also releases the guard on validation failure, setter error or transport failure. A slow
`send_func` extends the time the guard is held. Account for this in the transport. Reads do not acquire
this guard. The application must ensure read consistency. A custom handler that modifies data must set
the `MB_CUSTOM_FUNCTION_WRITES_DATA` flag in `MbCustomFunctionItem.flags`.

Keep `MbWriteGuard` and its context valid for the lifetime of both ports. Change the binding only when
the instance is idle. `mbSetWriteGuard(..., NULL)` disables the guard. If the feature is disabled or no
object is bound, the library does not serialize writes between ports. Each `MbBase` still needs a single
owner. This mechanism does not permit concurrent calls on one instance.

### Request completion and deferred storage

A successful reply confirms that the protocol operation completed in the application’s working state. A
post-write handler can set a save flag. The application can write the settings to flash later. The
application controls physical persistence. Coordinate the flag, the settings snapshot and changes that
arrive while saving. `MbWriteGuard` is released before a deferred operation completes. If necessary,
continue to inhibit writes through the application’s shared admission mechanism.

The application supplies transport, frame detection, RS-485 direction control, authentication and
access-level assignment. Yambex checks assigned access levels. It adds no authentication messages to
Modbus.

## Port service state

With `MB_FEATURE_SERVICE_STATE` enabled, the following states are available:

| State | Unicast request result |
| --- | --- |
| `MB_SERVICE_STATE_NORMAL` | Normal processing. |
| `MB_SERVICE_STATE_BUSY` | Exception `0x06`. |
| `MB_SERVICE_STATE_ACKNOWLEDGE` | Exception `0x05`. |

Change the state through `mbSetServiceState(...)`. If the state rejects the request, the core does not
access the tables or call data callbacks. An RTU broadcast request changes no data and receives no
reply.

The sequence is frame and function validation, shared write guard, pre-request hook, service state, data
processing, send attempt, post-write handlers, post-request hook and guard release. A pre-request
rejection takes precedence over the port’s service state.

## Checking the integration

| Condition | What to check |
| --- | --- |
| The second interface writes while the first is busy | Check for `0x06`, unchanged data and a successful retry after release. |
| Validation or application fails | Check which changes persist under the selected policy and that the guard is released. |
| The transport fails | Data can already have changed. Check the send result separately. |
| Saving is deferred | Check that new writes remain consistent with the save flag and the copy being saved. |
| The reply is transmitted by DMA | Keep the buffer unchanged until transmission completes. |
| An interrupt supplies data | Coordinate both individual and group reads with updates. |
| The access timer runs separately | Prevent concurrent modification of the same `MbBase`. |

Desktop checks exercise the core contract. Verify scheduling, interrupts, drivers and load on the target
device. See [measurement conditions and host tests](technical/measurements.md). See also [register model](03-register-model.md),
[data types](04-data-types-and-callbacks.md) and [diagnostics](practice/09-testing-and-diagnostics.md).

## Request boundaries and concurrent access

Splitting a write across several FC16 requests does not make them a single transaction. `PREVALIDATE`
makes two passes within one request. It does not implement separate Prepare/Commit commands. See
[integration details](technical/integration-boundaries.md) for the FreeRTOS mutex conditions, deferred
action mask and map builder.

## Adding another role or transport

Allocate a separate `MbMaster` for outgoing requests and `MbBase` for incoming requests. Route each
event to the instance that owns the line or connection. If the Master publishes data read by the Slave,
protect those fields consistently across all tasks. Allocate separate transmit and receive state for
each independent line.

[Using both roles in one application](../../examples/11_master_integration/coexist.c) ·
[RTU](09-rtu-stream-check.md) · [TCP](tcp-integration.md)

[Diagram of concurrent writes through two interfaces](../UML_DIAGRAMS.en.md#concurrent-writes-through-two-ports).

### Application safeguards

Serialize calls to a given instance. Separate instances can reference shared data. Use a snapshot or common lock for a coherent multi-field read. For TCP keep stream parsing state per connection. The number of connections alone does not determine the number of `MbBase` objects.

The `BUFFERED` policy defers direct storage changes. It cannot undo external effects of an earlier setter. Access levels restrict map operations. Peer authentication belongs to the surrounding system.
