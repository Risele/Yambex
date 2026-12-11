# Slave API reference

[Русский](../ru/slave-api.md)

For declarations, see [yambex.h](../../src/yambex.h). Select a function family below or search this page
by name. Structure members depend on the [configuration reference](06-configuration.md).

## Initialization and address

Pass an unused instance, a local address from 1 to 247, an output buffer of at least 12 bytes and a send
callback to `mbInit`. Size the buffer for the largest complete frame permitted by your request
configuration. Keep the buffer and contexts available. If initialization fails, do not start processing
requests. `mbSetAddress` returns −1 for an invalid address or one that is already in use. To use
additional addresses, enable `MB_FEATURE_MULTI_ADDRESS`. A transport change takes effect at the start of
the next frame. For TCP, enable `MB_ENABLE_TCP`.

```c
int8_t mbInit(MbBase* mb,
              uint8_t slave_address,
              uint8_t* output_buffer,
              uint16_t output_size,
              MbSendFn send_func,
              void* send_ctx,
              void* user_ctx);
uint8_t mbIsValidAddress(uint8_t address);
int8_t mbSetAddress(MbBase* mb, uint8_t new_address);
int8_t mbSetAddressListItem(MbBase* mb, uint8_t list_index, uint8_t new_address);
int8_t mbSetProtocolMode(MbBase* mb, uint8_t mode);
int8_t mbGetProtocolMode(const MbBase* mb);
```

## Map

Set the table references and entry counts in `MbTableRefs`. If the builder succeeds, use the populated
`MbTableMap`. Keep the map, entries, fields and callbacks valid after binding. `mbBindMap` binds a
prepared map. The `MB_STATIC_MAP_ONLY` profile omits the builder.
[Entry formats and table macros](../registers/REGISTER_CAPABILITIES_EN.md) ·
[Static map](technical/static-map-profile.md).

```c
int8_t mbBuildMap(MbTableMap* out_map, const MbTableRefs* refs);
void mbBindMap(MbBase* mb, const MbTableMap* map);
int8_t mbBuildAndBindMap(MbBase* mb,
                         MbTableMap* out_map,
                         const MbTableRefs* refs);
```

## Request admission

Call binding functions while the instance is idle. `MbWriteGuard` requires `MB_FEATURE_WRITE_GUARD` and
a pair of acquire and release callbacks. Keep the structure and context valid for the lifetime of the
binding. Enable `MB_FEATURE_EXTERNAL_BUSY` for an external busy state or `MB_FEATURE_SERVICE_STATE` for
the port’s own busy state. `MB_FEATURE_REQUEST_HOOKS` enables pre-request and post-request callbacks and
range descriptions. Check the status returned by `mbDescribeRequestAccess` before using the output
structure. [Selecting a mutex](technical/request-access.md).

```c
int8_t mbSetWriteGuard(MbBase* mb, const MbWriteGuard* guard);
int8_t mbBindBusyFlag(MbBase* mb, const bool* flag, MbBusyScope scope);
int8_t mbBindBusyReader(MbBase* mb, MbBusyReader reader, const void* ctx, MbBusyScope scope);
int8_t mbSetPreRequestHook(MbBase* mb, MbPreRequestHook hook, void* ctx);
int8_t mbSetPostRequestHook(MbBase* mb, MbPostRequestHook hook, void* ctx);
MbRequestAccessStatus mbDescribeRequestAccess(MbBase* mb,
    const MbValidationResult* request, MbRequestAccess* access);
int8_t mbSetServiceState(MbBase* mb, MbServiceState state);
MbServiceState mbGetServiceState(const MbBase* mb);
```

## Access and timeouts

Set read and write levels separately. With `MB_FEATURE_ACCESS_CONTROL` and `MB_FEATURE_ACCESS_TIMEOUT`
enabled, the application defines the tick period and calls `mbAccessTimeoutTick`. Specify times in units
of this tick. [Access levels and reset conditions](05-access-and-validation.md).

```c
void mbSetReadAccessLevel(MbBase* mb, MbAccessLevel level);
MbAccessLevel mbGetReadAccessLevel(MbBase* mb);
void mbSetWriteAccessLevel(MbBase* mb, MbAccessLevel level);
MbAccessLevel mbGetWriteAccessLevel(MbBase* mb);
void mbSetReadAccessTimeoutForLevel(MbBase* mb, MbAccessLevel level, uint16_t ticks);
void mbSetWriteAccessTimeoutForLevel(MbBase* mb, MbAccessLevel level, uint16_t ticks);
uint16_t mbGetReadAccessTimeoutRemaining(MbBase* mb);
uint16_t mbGetWriteAccessTimeoutRemaining(MbBase* mb);
void mbAccessTimeoutTick(MbBase* mb);
```

## Frame and result

Pass the complete frame and its actual length in bytes. Keep the buffer available until the call
returns. `MbProcessResult` contains `validation_status`, `exception_code`, `application_success`,
`send_attempted`, `send_status`, `outcome` and the reply length. The check functions read the instance’s
input state. `mbValidateTcpFrame` is available with `MB_ENABLE_TCP`. For a ring buffer, enable
`MB_FEATURE_FRAME_READER`. The read callback must copy the full requested range. If it fails, the core
sends no reply.

```c
MbProcessResult mbProcessFrame(MbBase* mb, uint8_t* ucInData, uint16_t usLength);
MbProcessResult mbProcessFrameFromReader(MbBase* mb,
                                         uint16_t frame_len,
                                         MbFrameReadFn read,
                                         void* ctx);
MbValidationResult mbValidateRequest(MbBase* mb);
MbValidationResult mbValidateRtuFrame(MbBase* mb);
MbValidationResult mbValidateTcpFrame(MbBase* mb);
```

## RTU stream and CRC

Initialize the state at the start of each new frame. Update it exactly once for each byte. Read the
status after detecting the end of the frame. For a complete buffer, `mbCalculateCrc` returns the
checksum. Transmit its low byte first. [Receiving RTU](09-rtu-stream-check.md).

```c
void mbRtuStreamCheckInit(MbRtuStreamCheck* check);
void mbRtuStreamCheckUpdate(MbRtuStreamCheck* check, uint8_t byte);
MbRtuStreamResult mbRtuStreamCheckResult(const MbBase* mb,
                                         const MbRtuStreamCheck* check);
uint16_t mbCrcInit(void);
uint16_t mbCrcUpdate(uint16_t crc, uint8_t byte);
uint8_t mbRtuCrcIsComplete(uint16_t crc);
uint16_t mbCalculateCrc(const uint8_t* data, uint16_t length);
```

## Reading requests and building replies

These functions use the instance’s active buffers. Check the function format and index range before
accessing data. For functions with `Bytes`, specify the starting offset and count in bytes of packed
bits. They return 0 on success and −1 for invalid arguments or an out-of-range access. A single-register
or single-bit index is relative to the data in the current request.

```c
void mbWriteCoilBitToResponse(MbBase* mb, uint16_t index, uint8_t value);
void mbWriteCoilsToResponse(MbBase* mb, uint16_t start, const uint8_t* data, uint16_t length);
int8_t mbWriteCoilBytesToResponse(MbBase* mb, uint16_t start_byte,
                                   const uint8_t* data, uint16_t byte_count);
void mbWriteRegisterToResponse(MbBase* mb, uint16_t index, uint16_t value);
void mbWriteRegistersToResponse(MbBase* mb, uint16_t start, const uint16_t* data, uint16_t length);
uint8_t mbReadCoilFromRequest(MbBase* mb, uint16_t index);
int8_t mbReadCoilBytesFromRequest(MbBase* mb, uint16_t start_byte,
                                   uint8_t* data, uint16_t byte_count);
uint16_t mbReadRegisterFromRequest(MbBase* mb, uint16_t index);
```

## Statistics

Pass a writable `MbStats` to receive a copy of the counters. Enable `MB_FEATURE_STATS` to collect
statistics. Coordinate reads and resets with the instance owner.

```c
void mbGetStatistics(MbBase* mb, MbStats* stats);
void mbResetStatistics(MbBase* mb);
```

## Table binding and rules

Create `MbTableRefs` with `mbTableRefsInit`. For data, use `mbTableRefsSetHoldingRegs`,
`mbTableRefsSetInputRegs`, `mbTableRefsSetCoils` or `mbTableRefsSetDiscreteInputs`. Pass the pointer and
actual entry count for each table. `MB_TABLE_ARRAY` expands to this argument pair. For an optional table
with no entries, pass `NULL, 0`. The entry type depends on the address space and the purpose of the
rule. Use `MB_DEFINE_MAP`, `MB_DECLARE_MAP` and `MB_BIND_MAP` to prepare and bind a single map
definition.

[Table binding functions](technical/table-ref-macros.md) ·
[Entries by address space](../registers/REGISTER_CAPABILITIES_EN.md) ·
[Fields and rules with X-macros](technical/x-macro.md)

## Custom functions

With `MB_FEATURE_CUSTOM_FUNCTIONS` enabled, pass an immutable `MbCustomFunctionItem` table sorted by
function code to `mbBindCustomFunctions`. Pass `NULL, 0` to remove the binding. If validation fails, the
previously bound table stays in effect.

Inside the handler, `MbCustomFunctionContext` applies to the current request. Read the function code,
length and broadcast flag. Read offsets start at the first data byte after the function code. Read and
check all required bytes before calling `mbCustomResponseBegin`. Once reply construction begins, the
original bytes are no longer available. Check the result of each read and write before continuing.
[Processing order and example](11-custom-function-codes.md).

```c
int8_t mbBindCustomFunctions(MbBase* mb,
                             const MbCustomFunctionItem* items,
                             uint16_t count);
uint8_t mbCustomFunctionCode(const MbCustomFunctionContext* request);
uint8_t mbCustomIsBroadcast(const MbCustomFunctionContext* request);
uint16_t mbCustomRequestLength(const MbCustomFunctionContext* request);
int8_t mbCustomRequestReadSpan(MbCustomFunctionContext* request,
                               uint16_t offset,
                               uint8_t* dst,
                               uint16_t length);
int8_t mbCustomRequestReadU8(MbCustomFunctionContext* request,
                             uint16_t offset,
                             uint8_t* value);
int8_t mbCustomRequestReadU16(MbCustomFunctionContext* request,
                              uint16_t offset,
                              uint16_t* value);
int8_t mbCustomResponseBegin(MbCustomFunctionContext* request);
int8_t mbCustomResponseWriteSpan(MbCustomFunctionContext* request,
                                 const uint8_t* src,
                                 uint16_t length);
int8_t mbCustomResponseWriteU8(MbCustomFunctionContext* request,
                               uint8_t value);
int8_t mbCustomResponseWriteU16(MbCustomFunctionContext* request,
                                uint16_t value);
```
