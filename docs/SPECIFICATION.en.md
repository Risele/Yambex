# Yambex 1.0.1 functions and limits

[Русский](SPECIFICATION.md)

## 1. Scope

Both roles support the standard operations below. The request address is 16 bits wide. The last address
in a range must not exceed 65535. The table gives the protocol limits per request. For Slave, the build
configuration, available map and reply buffer impose additional limits.

| Function | Address space and operation | Quantity | Data in a successful unicast reply |
| --- | --- | --- | --- |
| FC01 | Read Coils | 1–2000 bits | Byte count and packed bits, least significant bit first |
| FC02 | Read Discrete Inputs | 1–2000 bits | Same as FC01 |
| FC03 | Read Holding Registers | 1–125 registers | Byte count and two bytes per register |
| FC04 | Read Input Registers | 1–125 registers | Same as FC03 |
| FC05 | Write one Coil | 1 bit | Address and written value (`FF 00` or `00 00`) |
| FC06 | Write one Holding Register | 1 register | Address and written value |
| FC15 | Write Coils | 1–1968 bits | Start address and number of bits written |
| FC16 | Write Holding Registers | 1–123 registers | Start address and number of registers written |

The function body is the same in RTU and TCP. The maximum size of a complete frame is 256 bytes for RTU
and 260 bytes for TCP. An RTU broadcast write receives no reply. The Master
[role settings](en/master-configuration.md) determine which standard functions are available.

Disabling an address space with its `MB_DISABLE_*` option also disables its function codes. A unicast
request for a disabled function returns `MB_STATUS_ILLEGAL_FUNCTION`. If the function is enabled but its
table is absent, the result is `MB_STATUS_ILLEGAL_DATA_ADDRESS`.

`MB_FEATURE_CUSTOM_FUNCTIONS` enables the custom function table. The table cannot override FC1–6/15/16,
even if their address spaces are disabled. A custom handler for another standard function must implement
that function’s specified semantics. Defining the FC constant alone does not enable its handler. For the
full contract, see [custom functions](en/11-custom-function-codes.md).

## 2. Build and configuration

Include `yambex.h` to use the public interface. Compile the core and application translation units with
identical settings, types and target parameters. Different configurations need not be binary compatible.
Rebuild the entire application and core after changing the configuration, public headers or application
types.

Select the application’s configuration header with `YAMBEX_PROJECT_CONFIG_HEADER`. In that header, first
include `<yambex_config.h>`, then override values with `#undef` and `#define`. Select
application-defined types with `YAMBEX_USER_TYPES_HEADER`. No manual configuration identifier is
required.

Enable a feature switch by defining its macro with an empty replacement list. The forms
`#define MB_FEATURE_X 0` and `#define MB_FEATURE_X 1` are invalid. Numeric parameters and policy macros
take values. Unused parameters can stay in the shared header when their parent feature is disabled. For
the complete list, see [configuration](en/06-configuration.md).

## 3. Lifetime and ownership

Give each independently serviced interface or TCP session its own `MbBase` and reply buffer. Serialize
all calls on a given instance, including changes to its address, access levels, timers and bindings.
Coordinate `mbAccessTimeoutTick(...)` with all other calls on that instance.

Keep `MbTableMap` and its tables valid throughout use. After building an immutable map, you can bind it
to several instances. Protect shared values referenced by the entries separately. The core uses
`MbTableRefs` only during map construction and does not retain its address. Keep the contexts, callbacks
and guard objects valid for the duration of their use.

Read shared data directly through pointers while holding the application mutex. Keep named fields in a
single primary data structure. Producers publish each coherent group under the same mutex used by Modbus
handlers. The core does not require a separate snapshot.

If the pre-request hook acquires the mutex and the post-request hook releases it, the mutex stays locked
during `send_func` and the post-write handlers. Track acquisition per instance. Release only resources
acquired for the current request. `MbWriteGuard` does not replace this ownership contract. Do not use it
to acquire the same nonrecursive mutex twice. For the full sequence, see
[direct access](en/02-integration-model.md#direct-data-access-under-a-mutex).

With `MB_FEATURE_REQUEST_HOOKS` enabled, use `mbDescribeRequestAccess` to select locks by address range.
It describes the intended access. The normal permission checks still apply.
[Contract and example](en/technical/request-access.md). Keep `send_func` free of network waits. Copying
data into the network stack alone does not guarantee a nonblocking call.
[Send requirements](en/technical/integration-boundaries.md#sending-while-holding-a-mutex).

Keep the map, bindings and validation conditions stable throughout the request. Request hooks cannot
guard the entire `MbBase` call. Some processing precedes the hooks. See
[integration](en/02-integration-model.md).

## 4. Input and output buffers

`mbInit(...)` rejects a reply buffer smaller than 12 bytes. Allocate enough space for every reply the
application permits. A complete RTU frame can occupy up to 256 bytes, and a complete TCP frame up to 260
bytes. The library checks lengths. The application must still supply enough storage.

For `mbProcessFrame(...)`, retain the input frame until the function returns. When input and output
share an array, building the reply can overwrite the original bytes. If a later handler needs request
parameters, save their values before building the reply. Prevent concurrent changes to the input by the
application. Use separate buffers except when shared-buffer mode is explicitly enabled:

| Case | Result |
| --- | --- |
| Separate nonoverlapping arrays | Permitted |
| Same starting address with `MB_SHARED_FRAME_BUFFER` | Permitted if the frame fits in the output buffer |
| Same starting address without this setting | `MB_PROCESS_INVALID_ARGUMENT` before processing |
| Partial overlap | `MB_PROCESS_INVALID_ARGUMENT` in any configuration |
| `MB_SHARED_FRAME_BUFFER` together with `MB_CLEAR_INPUT_AFTER_PROCESS` | Compilation error |
| `MB_SHARED_FRAME_BUFFER` together with `MB_CLEAR_OUTPUT_AFTER_SEND` | Compilation error |

`MB_CLEAR_INPUT_AFTER_PROCESS` clears the writable contiguous input buffer after processing.
`MB_CLEAR_OUTPUT_AFTER_SEND` clears the output buffer before preparing the next reply. It does not
confirm physical transmission completion.

With `MB_FEATURE_FRAME_READER` enabled, the application can supply bytes through a read callback to
`mbProcessFrameFromReader(...)`. Keep the source stable and outside the region that the output buffer
can overwrite. The core cannot detect memory overlap hidden inside the read callback.

After `send_func`, the transport must have its own copy of the reply or retain the reply buffer until
transmission finishes. Wait for buffer release before calling any processing function that could modify
it. The core builds replies in stages. On failure it does not guarantee an atomic buffer update or
preservation of the old contents.

## 5. Addresses and frames

The RTU device address range is `1..247`. Address `0` designates a broadcast request and receives no
reply. `MB_DISABLE_BROADCAST` disables broadcast processing. `MB_FEATURE_MULTI_ADDRESS` adds local
addresses to one RTU instance.

For TCP, the core accepts the Unit Identifier and copies it into the reply without applying the RTU
address list. A zero Unit Identifier in TCP does not designate an RTU broadcast. The core also copies
the Transaction Identifier into the reply. TCP uses an MBAP header and does not use the RTU CRC. The
application must extract one complete frame from the TCP stream. One socket read can return a partial
frame or several frames.

Register and bit addresses range over `0..65535`. A nonempty range is valid if its last address does not
exceed `65535`. Reads and writes at address `65535` are permitted. A range that overflows is rejected.
It does not wrap to address `0`.

The core checks the RTU CRC over the complete frame, including both CRC bytes. The correct remainder is
zero. `mbCrcUpdate(...)` and `MbRtuStreamCheck` provide a preliminary receive check. The receiver must
still detect frame boundaries, and the core checks the frame again.

## 6. Tables and rules

Sort data table entries by ascending address. Their ranges must not overlap. Value rules can overlap and
run in order. Access rules and post-write rules must not overlap within their tables. There is no
end-of-table sentinel. Each table reference contains a pointer and the exact number of active entries.
`NULL, 0u` indicates an absent table. `MB_TABLE_ARRAY(array)` supplies an array and its length. For a
pointer, specify the length explicitly. The functions that bind each table category have fixed
signatures. Separate rule-binding helpers accept an actual array.

`HREG_FIELD_A*` and `IREG_FIELD_A*` expand matching named fields from an array of structures into
ordinary descriptors with direct pointers. `count` selects from `1` through `256` entries. Its argument
must expand to an unsuffixed decimal integer. Entry format, table storage and write policies are the
same as for descriptors listed individually. The macros provide no synchronization. The compiler checks
the selected array range, field sizes and address range. Type checking and pointer detection depend on
the language and compiler. See the
[register model guide](en/03-register-model.md#fields-in-an-array-of-structures). Built-in scalars and
compound types from `YAMBEX_USER_TYPES` are supported. `words` supplies the Modbus width and
`sizeof(native_type)` supplies the object size. Pass an `MB_TYPE_*` identifier or a macro that expands
to one. The standard conversions and `MbValue` working value still apply.

`COIL_FIELD_A*` and `DI_FIELD_A*` provide the same direct mapping for a one-byte Boolean field or a
complete `uint8_t/uint16_t/uint32_t/uint64_t` bit mask. This interface does not select one bit within a
mask or support C bit-fields.

`MB_RULE_REPEAT` repeats access, validation and post-write rules. `MB_RANGE_REPEAT` repeats two-argument
broadcast permission ranges. Both forms check the address, length, stride and end of each entry at
compile time. `MB_TABLE_REPEAT` passes the index to an application macro for arbitrary entries,
including callbacks with different contexts. It adds no checks on the generated contents. The limit of
`1`–`256` repetitions applies to one macro call. The Slave map can contain more entries. Nested
repetition is unsupported. An unknown numeric count produces the
`MB_ERROR_TABLE_REPEAT_COUNT_MUST_BE_1_TO_256` diagnostic. Map builder and configuration requirements
still apply. [Full contract](en/05-access-and-validation.md#repeating-rule-entries).

`mbBuildMap(...)` checks the map and `mbBindMap(...)` binds it. `mbBuildAndBindMap(...)` combines these
operations. Check the return value even when using a log or debug assertion. With
`MB_DISABLE_TABLE_VALIDATION`, semantic table checks are disabled. The pointer and count in each table
reference must still agree. `MB_STATIC_MAP_ONLY` removes the builder and requires a map that has already
been checked. For a directly addressable static C++11 map, the common `MB_TABLE` and `MB_DEFINE_MAP`
macros automatically prepare it with `constexpr`. In C99, with RAM tables or on AVR, `MB_BIND_MAP` calls
the ordinary builder. Declare `MB_DECLARE_MAP` to use the same binding from C and C++. Bind the map
while all users are stopped. Binding provides no internal synchronization. Explicit
`MB_DEFINE_STATIC_MAP` remains available. The core and the ordinary builder use C99.
[Contract](en/technical/static-map-profile.md).

`MB_TABLE_PRE` and `MB_TABLE_POST` control table placement. The default is read-only storage. AVR uses a
special flash access method. `MB_TABLE_IN_RAM` selects RAM. Descriptor placement does not determine data
placement. Direct storage used for writes must be writable.

The core finds the first overlapping descriptor by binary search, then traverses the affected range in
order. It does not allocate an additional index in RAM.

For Holding Registers and Coils validation tables, the builder saves the maximum rule length in
`max_span`. Using the start address and that length, the core skips earlier entries by binary search and
checks the remaining candidates for overlap in declaration order. During a pass, the lower bound
advances with the current address. A long rule near the start of the table widens the search window.
Setting `max_span` to zero in an explicitly defined map preserves a full traversal. Prepare the map
again after changing ranges in RAM. See [register model](en/03-register-model.md).

## 7. Values and application callbacks

Built-in types include 8-, 16-, 32- and 64-bit integers, `float` and `MB_TYPE_STRING`. Types with an
explicit byte-order suffix retain that byte order. You can redefine the short names for 32- and 64-bit
types only within the same underlying type. For application structures, use the `YAMBEX_USER_TYPES(X)`
catalog and conversion functions. Define these in the application without editing the library header.

`MbValue` contains representations of one value and the `bytes[MB_LONGEST_TYPE_BYTES]` array. Alignment
can make the union larger. The size of `MbBitValue` depends on `MB_LONGEST_BIT_TYPE_BYTES` (1, 2, 4 or
8). It is not always 8 bytes. The core processes scalar arrays one element at a time. Size working
storage for one element.

Getters and setters receive the descriptor start, offset, value, word or bit count and `user_ctx`. If a
callback is supplied, the core uses it. Otherwise it uses the direct pointer. For `BOOL`, each call
handles one bit. For `BITFIELD*`, each call handles one scalar. On the wire, Coils are packed starting
at the least significant bit of the byte. This packing is independent of CPU byte order.

A getter or setter return value of zero indicates success. A getter failure maps to
`MB_GETTER_ERROR_EXC_CODE` (`0x03` or `0x04`, default `0x04`). By default, a setter failure maps to
`MB_SETTER_VALIDATION_ERROR_CODE` (`0x03` or `0x04`). Explicit `MB_SETTER_EXC_ILLEGAL_DATA_VALUE` and
`MB_SETTER_EXC_SLAVE_DEVICE_FAILURE` select `0x03` and `0x04` respectively. These settings are
independent of access control.

A string has a capacity of `len * 2` bytes. A read stops at the first zero byte and pads the remainder
with `MB_STRING_PAD_CHAR`. A write copies the specified bytes without appending a terminating zero. A
partial write preserves the portion of the value outside the request. `MB_STRING_SWAP_BYTES_IN_WORDS`
swaps bytes within a word. `HREG_STRING_BUFFER*` and `IREG_STRING_BUFFER` check the capacity of an
actual array. An ordinary pointer does not expose the size of its object. For details, see
[data types](en/04-data-types-and-callbacks.md) and [application callbacks](CONTEXT_GUIDE_EN.md).

## 8. Access control and value validation

Define access and value rules separately from the data descriptors. If there is no access rule, level
`0` is required. If there is no value rule, no additional value check runs. The current read and write
levels are independent. `RO` and `ReadOnly` represent `MB_ACCESS_LEVEL_READ_ONLY`, which prohibits a
write at every current level. This value is neither the highest ordinary access level nor a read level.

The read and write timers are independent. `MB_ACCESS_TIMEOUT_INFINITE` equals `0u`. By default, expiry
resets the affected level to `0`. With `MB_ACCESS_TIMEOUT_EXPIRE_STEP_DOWN`, the level drops from `N` to
`N-1`. Previous levels are not stored. The application sets the timer tick period and serializes access
to its state.

Access control checks the assigned level. The device defines how to authenticate a client and grant a
level. The core adds no authentication exchange to Modbus. See
[access control and validation](en/05-access-and-validation.md).

## 9. Write policies

Before applying a write, the core checks request structure, address range, access and full-write
requirements. Value checks depend on `MB_WRITE_POLICY`:

`DIRECT` applies values in order. `PREVALIDATE` separates validation from application. `BUFFERED`
postpones changes to direct fields until preparation succeeds. See the
[write policy guide](en/write-policies.md) for the state after a callback failure and the staging buffer
formula.

`MB_HOLES_WRITE_IGNORE` permits unmapped addresses to be skipped. `MB_ACCESS_DENY_WRITE_IGNORE` permits
denied writes to be skipped. `MB_FULL_WRITE_SKIP_PARTIAL` permits an incomplete write to be skipped for
an item marked `write_full`. With these settings, a successful reply can cover only the accepted portion
of a request. The next mapped element still undergoes the normal checks and conversions. Document
enabled skip modes in the product’s protocol map. Partial reads are permitted. `write_full` applies only
to writes.

## 10. Shared write guard

With `MB_FEATURE_WRITE_GUARD`, bind one immutable `MbWriteGuard` to several independent `MbBase`
instances using `mbSetWriteGuard(...)`. `try_enter(ctx)` must acquire the shared guard atomically
without waiting and return a nonzero value only on success. `leave(ctx)` releases the guard. A plain
`volatile` flag checked and set in separate operations is insufficient.

The guard applies to FC5/6/15/16 and to custom functions marked `MB_CUSTOM_FUNCTION_WRITES_DATA`.
Acquisition takes place after frame validation and function recognition, before request hooks and value
checks. If acquisition fails, a unicast request receives `0x06`. An RTU broadcast request is rejected
without a reply. No application request hooks or data callbacks run on this path. The core does not
release a guard acquired by another owner.

After successful acquisition, the core releases the guard following `send_func`, post-write handlers and
the post-request hook, including on error paths. Reads do not acquire the write guard. A deferred flash
write after the function returns is outside the protected section. The guard does not permit concurrent
entry into one `MbBase` instance. For a complete example, see [integration](en/02-integration-model.md).

## 11. Completion and results

With `MB_FEATURE_POST_WRITE_HOOKS` enabled, range rules accumulate a bit mask of handlers for the
portions that reach execution. Each selected handler runs once, in ascending index order. Skipped
portions add no bits to the mask. If `PREVALIDATE` fails preliminary validation, these handlers do not
run. On an execution error, the selected handlers receive `success=false`.

`success` reports write success independently of reply delivery. Handlers run after the send attempt,
including if the transport fails. Broadcast writes have no send attempt. Handlers return no status and
cannot modify the reply. A typical handler sets a flag so that another task can write to flash later.
The application coordinates the saved copy with subsequent changes.

`MB_FEATURE_REQUEST_HOOKS` separately enables pre-request and post-request hooks. `MbPostRequestHook`
runs after an admitted request, a pre-request rejection or a rejection by the port’s service state. It
does not run for a damaged frame, a different RTU address, an unsupported function, a failed
`MbWriteGuard` acquisition or an external busy state. Do not use it to protect the entire `MbBase` call.

`MB_FEATURE_SERVICE_STATE` can return `0x06` or `0x05` before the core accesses data. A pre-request
rejection takes precedence over the port’s service state.

`MB_FEATURE_EXTERNAL_BUSY` adds `mbBindBusyFlag` and `mbBindBusyReader`. The core reads the external
state once after frame validation and before `MbWriteGuard` and the request hooks. `MB_BUSY_WRITES`
applies to FC5/6/15/16 and custom functions marked `MB_CUSTOM_FUNCTION_WRITES_DATA`. `MB_BUSY_ALL`
applies to all supported functions. An active state returns `0x06`. An RTU broadcast still receives no
reply. It takes precedence over `service_state` without changing it. A request already admitted
continues. `NULL` removes the binding. Serialize access to a plain `bool`. For concurrent writes, supply
a read callback that uses atomic access or application synchronization. This mechanism reports a state.
It does not provide mutual exclusion or atomic acquisition.
[Full contract](en/02-integration-model.md#external-busy-state).

`MbProcessResult` reports several independent results:

| Field | Meaning |
| --- | --- |
| `outcome` | Overall processing outcome, including no reply or a transport failure. |
| `validation_status` | Frame validation result or `MB_VAL_NOT_RUN`. |
| `application_success` | The handler completed without a Modbus exception. |
| `exception_code` | Exception code generated, or zero. |
| `send_attempted`, `send_status` | Whether the core called the send callback and whether the callback accepted the reply. |
| `response_length` | Length of the prepared frame, including after a transport failure. |

`MB_SEND_OK` confirms that the transport accepted the bytes. It does not confirm DMA completion, client
delivery or a flash write. A send failure does not undo a write already applied. Examine the individual
results before deciding whether the operation succeeded.

## Optional Master role

The Master has a separate `MbMaster`, independent transport and FC settings, external TX and explicit
result ownership. `MbBase` is the Slave context. Both roles share CRC, constants and the type catalog.
The TCP core accepts a complete ADU from the device adapter. The immutable model profile can be shared
across lines. Device data, path and run state are separate. For group writes, the core reads source
pointers under the lock only while constructing the current frame. It makes no group-wide snapshot and
performs no automatic retries. Read data are published after each reply or after the entire group, using
the supplied workspace. `MB_FEATURE_MASTER_FIELDS` provides the same mechanism for one accepted standard
read request without running a group. After conversion, the core result is released before any wait for
the publication lock. The per-operation lock and the metadata hook inside that lock can be enabled
independently. The selected binding also supplies the version. An alternate binding does not
automatically inherit the device’s version. Cancelling field processing does not cancel transport.
`YAMBEX_MASTER_TYPES` restricts only numeric conversions in the Master. Static C++11 plans and ordinary
C99 plans use a single field description. Disabling the builder does not remove startup resource checks.
For the layer contracts, see [fields](MASTER_FIELDS_EN.md) and [group plans](en/master-groups.md). For
the contract, sources and limitations, see the [Master guide](MASTER_GUIDE_EN.md).

## Verification scope

The [test and measurement matrix](en/technical/measurements.md) distinguishes Cortex-M4 links, host execution and Slave board tests. The FC01 and FC02 test maps one bit of a BITFIELD8 at address 65535. The response carries the low bit with the remaining response byte bits cleared.
