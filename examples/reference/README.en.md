# Integration reference examples

[Русский](README.md)

These files are outside the core’s public API. The application supplies its drivers and synchronization
mechanisms.

- `mb_sync_patterns.h/.c` contains pairs of pre-request and post-request hooks. Use
  `MbExampleRequestMutex` for direct access to primary data under a shared mutex.
  `MbExampleRequestSnapshot` illustrates using a copy when the requirements justify one. Neither adapter
  protects the entire `MbBase` instance.
- `mb_tcp_accumulator.h/.c` assembles a TCP stream in a fixed application buffer using the MBAP length,
  without dynamic allocation.
- `mb_register_tables.h` demonstrates descriptors, access rules, value validation and post-write
  handling.
- [Example 08](../08_rx_buffer_pipeline/README.en.md) reads from a ring buffer.
- [Example 01 for STM32](../01_minimal_registers/STM32_bare_metal/README.en.md) is a template with
  platform functions.

Each `MbExampleRequestMutex` / `MbExampleRequestSnapshot` belongs to one port. Do not share an object
containing `held` or `active` between concurrent requests. Separate adapters can reference one shared
external mutex.

Producer tasks must publish the complete group under the same mutex used by `mbExampleRequestMutexPre` /
`mbExampleRequestMutexPost`. If the mutex is held, the pre-request hook returns `0x06`. The lock also
covers sending and completion handlers. Callbacks within a request must not reacquire it. The map refers
to named fields in the original structures. No separate byte array with request-dependent meaning is
required.

For two interfaces that write shared data, enable `MB_FEATURE_WRITE_GUARD` and use the core’s
`MbWriteGuard`. Bind one shared object to both `MbBase` instances. If atomic acquisition fails, the
second request receives `0x06`. This mechanism does not protect reads or concurrent entry into one
`MbBase`. The write guard controls admission and the data mutex protects shared values. Do not have both
the guard and request hook acquire the same nonrecursive mutex. See
[integration model](../../docs/en/02-integration-model.md).

## Static FreeRTOS mutex

`mb_freertos_mutex.h/.c` uses `xSemaphoreCreateMutexStatic`. Enable `configUSE_MUTEXES` and
`configSUPPORT_STATIC_ALLOCATION`. Initialize one `MbExampleFreeRtosMutex` before starting its users and
check the result. For Slave, pass `mbExampleFreeRtosTryLock` and `mbExampleFreeRtosUnlock` to a separate
`MbExampleRequestMutex` for each port, using the same `ctx` pointer. For Master, use
`mbExampleFreeRtosMasterTryLock` and the same release function. Add adapter functions if the context
also contains data.

All producers must use the same mutex. Use a mutex for this purpose rather than a binary semaphore. A
zero-wait acquisition by itself does not trigger priority inheritance. Do not hold the mutex during RTU
reception or device polling. Avoid spinning on a failed acquisition. Do not call these functions from an
ISR. Release only after successful acquisition.

The table example uses `MB_TABLE(Type, name)` for data and rules. Its ordinary save flags assume one
owner. For concurrent access, protect setting bits and taking and clearing them. `PREVALIDATE` applies
within a single request. [Detailed requirements](../../docs/en/technical/integration-boundaries.md).


## Selecting mutexes by address range

`mb_range_mutex.h/.c` demonstrates `mbDescribeRequestAccess`. The application supplies a
`MbExampleDataGroup` array with the address space, inclusive address bounds and acquire and release
callbacks. This ordinary application table requires directly addressable memory. Group address ranges
can overlap, but each entry must represent a separate mutex. Do not acquire the same nonrecursive mutex
twice.

Use the same group order for all ports. Give each port its own `MbExampleRangeMutex` initialized with
`held=0`. The example supports 1 to 32 groups. Install `mbExampleRangeMutexPre` and
`mbExampleRangeMutexPost` as a pair. Data producers must use the same acquisition order. A request
spanning two groups acquires both mutexes. If the second acquisition fails, the post-request hook
releases the first. For a custom function without a descriptor, the example acquires all groups. To
refine this policy, parse the custom function in the application.

Acquire callbacks must return without waiting for the resource. Keep `send_func` short as well. Accept
the complete reply into transport-owned memory without waiting or report failure. Copying into a network
stack does not by itself prevent an internal wait.
[Full contract](../../docs/en/technical/request-access.md).
