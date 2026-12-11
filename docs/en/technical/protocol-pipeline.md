# Frame processing

[Русский](../../ru/technical/protocol-pipeline.md)

This chapter describes processing order inside the core. See the
[integration model](../02-integration-model.md) for buffer ownership and synchronization requirements.

## Input and memory checks

`mbProcessFrame(...)` accepts one complete contiguous frame. The core checks arguments and buffer
overlap before processing. Identical buffers require `MB_SHARED_FRAME_BUFFER` and sufficient capacity.
Partial overlap is always invalid. The build rejects shared-buffer mode combined with
`MB_CLEAR_INPUT_AFTER_PROCESS` or `MB_CLEAR_OUTPUT_AFTER_SEND`.

With `MB_FEATURE_FRAME_READER` enabled, `mbProcessFrameFromReader(...)` reads the frame through an
application callback. Keep the source stable and separate from the reply. Internal
`mb_req_read_span(...)`, `mb_req_read_u8(...)` and `mb_req_read_u16(...)` operations check bounds and
read status. A zero data value is valid. Read success is reported separately.

The core resets the current reply state and applies any pending RTU/TCP mode change at the frame
boundary. The core constructs the reply in stages. On failure, check the result before assuming the
buffer is unchanged or ready to send.

## Address and framing

RTU checks the length, local or broadcast address and CRC. A frame addressed to another device is
discarded without a reply. The device address range is `1..247`. Additional addresses apply only to RTU.
With `MB_DISABLE_BROADCAST`, address `0` is also ignored.

TCP checks the length and MBAP. The Unit Identifier is copied to the reply without applying the RTU
address list. TCP uses neither CRC nor RTU broadcast semantics. The core separately checks whether it
can reply to the frame and whether it supports the function.

## Admission and request hooks

With `MB_FEATURE_EXTERNAL_BUSY`, the core first reads the bound application state if the
`MB_BUSY_WRITES` or `MB_BUSY_ALL` scope covers the function. An active state returns `0x06` for unicast
and rejects an RTU broadcast without a reply. It takes precedence over `MbWriteGuard`, request hooks and
`service_state`. This check acquires no lock and does not change the instance’s service state.
[Synchronization and binding](../02-integration-model.md#external-busy-state).

After recognizing a write, the core tries to acquire the bound `MbWriteGuard`. Enable
`MB_FEATURE_WRITE_GUARD` to apply this mechanism to FC5/6/15/16 and to custom functions marked
`MB_CUSTOM_FUNCTION_WRITES_DATA`. A failed acquisition returns `0x06` for unicast and rejects an RTU
broadcast without a reply. No application request hooks or data callbacks run on this path.

For an admitted write or a read, the core calls the pre-request hook. If the hook rejects the request,
processing stops. The core then checks the port service state if enabled. Only after those checks does
it call the function handler.

The guard does not permit concurrent entry into one `MbBase`. Reads do not acquire the write guard. An
invalid function-specific request format can produce an exception after the guard has been acquired.
Admission precedes parsing of function data.

## Read

The core checks request format, table, range and access restrictions. It finds the first descriptor by
binary search, then traverses the range. It obtains the value from a getter or pointer, converts it and
appends it to the reply. Partial reads are permitted regardless of `write_full`.

For gaps and denied reads, the selected policy either returns an exception or substitutes a fill value.
The application must keep related values from different sources consistent.

## Write

The core checks request format and quantity before data access. Before applying values, it checks
addresses, structure and access requirements. `MB_WRITE_POLICY` determines when value checks run:

- `DIRECT` checks and applies values in order.
- `PREVALIDATE` first validates every affected value without modifying state.
- `BUFFERED` stages data, invokes setters once and commits the staged direct values only after
  preparation succeeds.

An apply error stops the write. The core does not undo earlier application actions. For the full
contract, see [types and callbacks](../04-data-types-and-callbacks.md). The traversal cursor must
advance past `65535` without wrapping to zero. A permitted gap does not suppress processing of the next
descriptor.

An RTU broadcast write can be limited to additional permitted ranges. The ordinary access, value and
full-write checks still apply. If the permitted ranges cover only part of the request, the core rejects
the entire request.

## Reply and completion

The handler prepares normal reply data or an exception. The core adds CRC or MBAP and calls `send_func`
if a reply is permitted. `MB_SEND_OK` means that the transport accepted the bytes. Physical transmission
can finish later. A transport failure leaves any applied write in effect.

The core then calls the accumulated post-write handlers. They receive the outcome of the write even if
sending failed. There is no send attempt for a broadcast. A validation failure before execution does not
register post-write handlers.

The core then calls the post-request hook if the request reached the corresponding admission stage.
Finally, the core releases `MbWriteGuard` if it acquired it. A rejected request never releases another
owner’s guard. If enabled, clearing the contiguous input buffer comes after release.

## Diagnostics and limitations

`MbProcessResult` distinguishes validation, execution and transmission. With logging enabled, `REQ_RX`
refers to processing by this instance. `BUS_RX` at `6` level reports input observed before normal
filtering. Counters do not provide an atomic snapshot under concurrent access.

The [integration model](../02-integration-model.md) describes port state and mutex acquisition order.
The [Checks](../practice/09-testing-and-diagnostics.md) describe what can be verified on a computer and
what requires the device.
