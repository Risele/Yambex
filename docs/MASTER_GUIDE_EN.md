# Master: from request to result

[Русский](MASTER_GUIDE_RU.md)

The application owns the line and one `MbMaster` instance. The core builds a frame, processes transmit
and receive events and returns one result.
[First exchange with a working program](en/01-master-quick-start.md).

<a id="1-подключение-и-границы"></a>

## Separate configuration and descriptor storage

Use the [Master reference](en/master-configuration.md) to select the configuration header, transport
modules and descriptor storage.

## One operation without an operating system

1. Call `mbMasterInit` once with nonoverlapping TX and RX buffers. Do not reinitialize an active
   context. For TCP, a separate RX buffer is optional. The reply resides in a buffer retained by the
   adapter.
2. Fill in `MbMasterEndpoint` with the context, mode, address, path and time limits. For TCP, set a
   nonzero connection generation. `path` is an application-defined identifier.
3. Pass `MbMasterRequest` to `mbMasterStart`. Supply register data in Modbus byte order. Pack bits
   starting at the least significant bit of each byte. The group layer performs the typed conversion.
4. Get the frame by calling `mbMasterGetTx`. This call pins TX for the transport.
5. Deliver transport events to the context owner. `mbMasterOnTx` takes the cumulative number of accepted
   bytes, flags and the actual event timestamp.
6. Deliver RX, then call `mbMasterPoll` with the current monotonic time.
7. Take the result with `mbMasterTakeResult`, process its data and call `mbMasterReleaseResult`.
8. If the line requires recovery, restore it at the transport layer and call `mbMasterOnTransportReady`
   with the previous operation number.

`mbMasterStart` copies or constructs one outgoing frame. After accepting the request, the core no longer
retains the request descriptor or the original write buffer. It does not copy an entire group.

In example 13, the Master reads 15 registers starting at address 999. The reply timeout is 30,000 µs.
For firmware, select addresses and time limits from the device manual.

### Receiving an RTU reply directly into the assigned RX

UART can fill the RX buffer supplied to `mbMasterInit`. After writing stops, pass the complete frame to
`mbMasterOnRtuRx` with this pointer and the `MB_MASTER_RX_START | MB_MASTER_RX_END` flags. The core does
not copy the frame again.

For a fragment, the source can start exactly at `rx + rx_size`. With `START`, the position resets first,
so the destination becomes `rx`. The core copies data from a separate nonoverlapping source. Partial
overlap causes the core to reject the current frame. With `END`, the function returns
`MB_MASTER_FRAME_INVALID`. The core still checks the operation number, state, capacity, inter-byte gap,
CRC, address and reply parameters.

Use hardware events to mark frame boundaries. A zero CRC remainder does not establish a boundary. The
application stops UART/DMA writes during processing. Keep an accepted reply unchanged until result
release or until the core explicitly releases its hold. This includes a reply received before the
TX-complete event was processed. Check ownership before writing to RX. Rejecting a stale event cannot
undo a DMA write that has already modified memory.

[Example 11](../examples/11_master_integration/README.en.md) constructs a simulated reply directly in
the assigned RX buffer. This path requires no additional memory mode or read callback.

## Timing, cancellation and transport

Each context has one owner. Deliver RX/TX events with their original timestamps before the owner checks
deadlines. The core uses `uint32_t` microseconds and intervals shorter than `2^31`. Service active
contexts before half the counter range elapses. The core does not use RTC.

`mbMasterGetTx` pins TX. `MB_MASTER_TX_SENT` indicates that UART transmission physically finished or
that the TCP stack accepted all bytes. `MB_MASTER_TX_RELEASED` indicates that the transport has finished
reading the buffer. These events are independent. Pass the cumulative number of accepted bytes to
`mbMasterOnTx`. This count must never decrease. The adapter sets the transmit limit. `total_timeout_us`
sets the overall limit. Calling `mbMasterGetTx` again before `TX_SENT` can return the same frame. The
adapter tracks whether transmission has started, the operation number and the accepted byte offset.
Receiving the pointer again does not authorize retransmission of the frame. After `TX_RELEASED`, the
core still compares the original request with the reply. Keep TX unchanged until result release and
transport recovery are complete.

The core retains an early reply until the TX completion event. It withholds the final result until TX is
released. Cancellation does not authorize release of DMA memory. If the transport fails to confirm
release, the context remains busy. The application must restore the transport. Let the completion
callback return and release the result before starting another request on the same context.

If a candidate reply’s hardware timestamp precedes completion of request transmission, the core discards
the candidate and continues waiting. The deadline stays in effect and the operation has not timed out.
The core retains a reply with a later timestamp even if it processes the RX notification before the TX
notification.

If a write can have been transmitted, every outcome except `MB_MASTER_SUCCESS` leaves
`uncertain_write=true` set, including all exceptions and `MB_MASTER_UNCONFIRMED`. The application cannot
infer whether the write took effect. A validated exception preserves the original code. A partial write
or a lost reply beyond a gateway is still possible. This flag is conservative. The application can take
device-specific guarantees into account. The core does not retry.

| Object | Lifetime and modification rules |
| --- | --- |
| `MbMasterRequest`, the original PDU and standard write data | May be released after the start call accepts the request and returns. The data are already in TX |
| `MbMasterCustomFunction` and its `ctx` | Keep both until result release and transport recovery. Keep the descriptor unchanged |
| Context TX and RTU RX buffers | Keep the storage valid for the lifetime of the context. Leave the contents of the active operation unchanged |
| Accepted TCP frame | The adapter retains the unmodified buffer while `mbMasterRetainsTcpFrame` returns `true` |
| Plan, profile, device, field pointers and group workspace | Keep these valid until both the group and its executor job finish |

Group write source values can change between frames under the shared lock. The pointers, plan and
profile must remain unchanged while the group is active.

The RTU adapter sets START/END/BAD_GAP from hardware frame boundaries. A valid CRC does not establish
the end of a frame. After a lost boundary, timeout or cancellation, confirm recovery separately. A late
reply to a similar RTU request can be indistinguishable from a new reply. Set the recovery delay
according to the product and device requirements.

The TCP core accepts one complete ADU through `mbMasterOnTcpFrame`. If the result is
`MB_MASTER_FRAME_RETAINED`, the reply remains pinned while `mbMasterRetainsTcpFrame` returns `true`. The
adapter must keep the buffer unchanged. Normally `mbMasterReleaseResult` releases the buffer. After a TX
event, the core can reject an early candidate whose timestamp predates transmission completion. After
processing events, the owner checks `mbMasterRetainsTcpFrame`. If it returns `false`, the owner releases
the previous frame before passing the next one to the core. Cancellation alone does not release a
retained candidate. Complete the operation and release the result. `MbTcpFramer` is an optional helper
outside the core. It reports the number of bytes consumed and stops after one frame, so the caller can
retain the remaining bytes. After an invalid length, the helper stays in the error state until
explicitly initialized for a new stream. The application restores the network connection.


## Adding services to a single operation

- [Field processing](MASTER_FIELDS_EN.md) publishes values from one reply into an application structure.
- [Groups](en/master-groups.md) combine several requests and control when their data are published.
- The [Executor](en/master-executor.md) services the line queue.
- [Periodic polling](en/master-poll.md) schedules the next read.
- [Device discovery](en/master-discovery.md) matches read results against profiles.
- The [Master reference](en/master-api.md) lists call requirements and return values.

[Diagram of one Master request over RTU](UML_DIAGRAMS.en.md#one-master-request-over-rtu).
