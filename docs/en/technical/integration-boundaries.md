# Write, synchronization and map-building boundaries

[Русский](../../ru/technical/integration-boundaries.md)

`PREVALIDATE` validates and applies values within one request. A mutex protects data access. It cannot
combine separate client requests. Disabling table validation does not move map construction to compile
time.

## One request and multiple client packets

`PREVALIDATE` makes two passes in one request-processing call, first validating and then applying
values. The protocol has no separate Prepare and Commit commands for this policy. The library does not
leave the map busy waiting for the next packet. `MbWriteGuard` holds the guard only while the current
request is being processed.

If SCADA splits a 20-register write into two FC16 requests of 10 registers each, Yambex processes two
independent requests. If the second fails, the first write remains in effect. The core has no way to
know that the client treats both requests as a single operation. The boundary is one complete Modbus
ADU. A single TCP frame arriving in several socket reads is still one request.

Even within one ADU, guarantees depend on the policy:

- `DIRECT` can leave earlier values applied after a later failure.
- `PREVALIDATE` validates all values before applying any. Validation callbacks must leave state
  unchanged. To apply the complete update consistently, make application infallible after validation and
  use a common lock.
- `BUFFERED` delays changes to direct storage but cannot undo arbitrary callback actions.

A rule such as “registers 5 and 15 must sum to 100” requires the complete proposed values. Do not
compare one new field with another field’s old value. An individual validation callback does not
automatically receive every proposed field in the request. Use a compound type with a common check or
validate the complete request in the application. If a command must arrive in one piece, check FC,
address and quantity before modifying data. `_F` prohibits partial writes to one descriptor. Several
descriptors do not thereby form one transaction.

If the client cannot guarantee a single request, the device can define a staging area and a separate
register to apply the command. The device must then define completeness, version, owner, timeout,
validation and reset rules. This is an application protocol built on ordinary registers. Ordinary
measurements do not require such a staging area.

## FreeRTOS mutexes and priorities

For task mutual exclusion, use `xSemaphoreCreateMutexStatic` or `xSemaphoreCreateMutex` instead of a
binary semaphore. The static form requires no dynamic allocation. The task that acquired the mutex must
release it. Do not use this mutex from an interrupt.

If the mutex is held, `xSemaphoreTake(mutex, 0)` fails immediately. The task does not enter the mutex
wait state. This call alone does not trigger priority inheritance. Replacing a binary semaphore with a
mutex therefore does not bound busy time in a nonblocking Yambex integration. This follows from the
sequence of `xQueueSemaphoreTake` checks in
[FreeRTOS-Kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel/blob/V11.2.0/queue.c).

During integration:

1. Receive the complete RTU frame and poll external devices outside the data mutex. Receiving at 9600
   baud should not keep the data lock held for the duration of a frame.
2. On the Slave, pre-request and post-request locking also covers sending and completion handlers. Hand
   the reply to the transport promptly and respect buffer ownership. Do not wait for a slow transmission
   while holding the mutex.
3. On the Master, hold the lock only while building a frame or publishing data.
4. Do not spin on acquisition in a high-priority task. Limit the retry rate and choose priorities that
   let the owner run. If necessary, delegate the work to one owning task.
5. An adapter can deliberately use a bounded mutex wait outside the core’s nonblocking functions.
   Include this wait in its time budget.

[Static mutex example](../../../examples/reference/mb_freertos_mutex.c) demonstrates creation and
nonblocking acquisition. Measure latency on the target device.

## Shared deferred actions

The internal handler mask belongs to one `MbBase` with one owner. A shared application mask for pending
saves needs separate synchronization. Protect both setting bits and taking and clearing them. Reading
the mask, performing a long action and then clearing the mask can discard a new request. Take and clear
pending bits under a short lock before starting long work. Newly set bits remain for the next pass. The
device defines retry behavior on failure. `volatile` does not provide this protection. Use a queue if
every event and its parameters must be retained. A bit mask merges repeated events.

## Remaining checks with MB_DISABLE_TABLE_VALIDATION

A `static MB_TABLE(MbHoldingRegItem, holdings) = { ... };` declaration creates an ordinary descriptor
array at compile time. Initializers contain addresses, types and pointers. The compiler evaluates
`sizeof`, `offsetof` and structure-array field macros. This does not validate the full semantics of an
arbitrary map.

`MB_DISABLE_TABLE_VALIDATION` skips table checks in `mbBuildMap`, including ordering, overlaps and
calculation of the required working size from the table. `mbBuildMap` still constructs `MbTableMap` from
the pointers and counts in `MbTableRefs`, accounts for disabled features and performs basic argument
checks. `mbMake*TableInfo` still traverses data tables to calculate `min_addr` and `max_addr`. Disabling
validation does not remove this traversal. Register values are not copied and entries are not sorted.

`mbBindMap` stores a pointer to the prepared `MbTableMap` and, if logging is enabled, reports the entry
count. This step takes place at run time. Keep the map and all referenced objects valid.

This setting does not disable incoming request, access or value checks. These checks do not establish
that the map itself is valid. Before releasing a build with table validation disabled, verify the same
map and configuration. `NDEBUG` and `MB_DISABLE_TABLE_VALIDATION` are separate settings.

For a static map without a builder, use the separate
[MB_STATIC_MAP_ONLY profile](static-map-profile.md). It still cannot enforce every application
constraint at compile time. In C++11, `MB_DEFINE_MAP` checks the structure of an immutable directly
addressable map at compile time. In C99, with RAM tables or on AVR, `MB_BIND_MAP` uses the ordinary
builder. Use one table definition for both paths. Master plan preparation with `mbMasterGroupPrepare` is
a separate operation. `MB_DISABLE_TABLE_VALIDATION` does not disable it.


## Sending while holding a mutex

Keep `send_func` short. Avoid waiting for a network window or physical transmission completion. While
the shared data mutex is held, time spent in this callback delays everyone using that lock. Independent
instances that do not use the resource can still run. Whether a caller receives `DEVICE_BUSY` depends on
the application’s acquisition policy.

Prefer copying the complete reply into transport-owned queue storage with zero wait time. If there is no
space, return `MB_SEND_FAILED`. Queue the bytes or an object that already owns the complete frame. A
pointer to a mutable output buffer is insufficient. Success confirms acceptance of the full reply. It
does not confirm delivery to the client. A send error does not undo a write. Determine whether it can
already have taken effect before retrying.

In lwIP, `NETCONN_COPY` requests a memory copy. It does not prohibit blocking. `NETCONN_DONTBLOCK` is a
separate option. Check restrictions and permitted partial results for API and the stack version used in
the device. See [lwIP documentation](https://www.nongnu.org/lwip/2_1_x/group__netconn__tcp.html). Even a
nonblocking network call does not establish a worst-case adapter latency. Verify timing during hardware
acceptance.

Zero-copy transmission requires explicit ownership. Until UART/DMA/socket transmission finishes, nothing
can modify the output, including the next request, buffer clearing or completion handlers. Track this
state in the application. The Slave core has no separate TX release event like that of the Master. The
data mutex and ownership of the prepared reply are separate resources. Storing a pointer in an
asynchronous driver alone does not establish ownership.

## Request bytes in a shared buffer

`MB_SHARED_FRAME_BUFFER` permits the core to overwrite the request while preparing a reply, including an
exception reply. Once reply construction starts, the original bytes can change. The core need not erase
the entire frame at once. The position of its first write is outside the API contract.

Application checks use the supplied value and context. Completion callbacks must not parse the original
request again through a retained pointer. If later processing needs an address, Unit Identifier or
another parameter, save its value in the pre-request hook. For the range, use
[`mbDescribeRequestAccess`](request-access.md). Do not retain the pre-request hook’s
`MbValidationResult` pointer beyond the call. Copy the required fields into the port context.

For FC05/06/15/16, the core reads the request data it needs before overwriting them. Shared-buffer reads
and writes have been checked with DIRECT, PREVALIDATE and BUFFERED. Buffer clearing options are
incompatible with shared-buffer mode at compile time.

## Address 65535 and repeat counts

`mb_u16_range_end` checks the final address. For a nonzero count, it computes `count-1` and compares it
with `UINT16_MAX-first` before addition. The check also works with a 16-bit `int`. Address `65535` with
count `1` is valid. Count `2` at that address is rejected. Do not replace the check with unchecked
addition of `first+count`.

The `1..256` limit applies to **one call** of `HREG_FIELD_A*`, `IREG_FIELD_A*`, the bit variants and
rule repetition macros. A Slave map can contain more entries than this. Eight calls of 40 fields produce
320 descriptors within the per-call limit. Split a larger array across several `_FROM` calls, specifying
the first index and remote address of each part. The ordering and overlap requirements still apply. The
Master group planner has separate limits.

An unknown numeric count token such as `257` or `1024` produces
`MB_ERROR_TABLE_REPEAT_COUNT_MUST_BE_1_TO_256` before entries expand. The same C99-compatible mechanism
applies to data and rules. `static_assert` cannot execute before preprocessing. Parenthesized
expressions can produce ordinary syntax diagnostics. Supply an unsuffixed decimal token or a macro
expanding to one. Invalid input does not require the preprocessor to expand indefinitely.
