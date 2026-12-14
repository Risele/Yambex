# Request queue and line executor

[Русский](../ru/master-executor.md)

The executor gives the line to the next job after the previous job finishes. The line owner handles
transport events, expired deadlines and cancellations. Enable `MB_FEATURE_EXECUTOR`. To use a static
FreeRTOS queue, also enable `MB_FEATURE_EXECUTOR_FREERTOS`. `mbMasterGroupProtocol` connects the group
to the executor.

On a shared RTU bus, give one executor and one `MbMaster` instance ownership of the physical
line. Each device has its own endpoint with a unit address and can use the same Master instance and
its TX/RX buffers. Put periodic and on-demand requests through that same line owner.

The time limits cover different intervals, all in microseconds.

| Setting | Interval |
| --- | --- |
| `MbExecutorJob.start_timeout_us` | Time from `enqueued_us` to job start. Zero disables this queue deadline. |
| `mbMasterGroupBegin(..., now_us, timeout_us)` | Time from group begin across all parts, including waits for data locks and continuations. A group begun before submission also spends this budget in the queue. |
| `MbMasterEndpoint.total_timeout_us` | Time from the start of one Master operation, including transmission. |
| `MbMasterEndpoint.response_timeout_us` | Time from completed transmission to the reply for that operation. |

## Job order and FreeRTOS

Before calling `mbExecutorPoll`, deliver pending hardware events through `mbExecutorEvent` with their
original timestamps. The executor checks deadlines before calling `MbMasterGroupJob.service`. This
callback services transmission startup, cancellation and recovery. Deliver pending events before calling
it.

If a queued job expires or is cancelled before it starts, the executor calls `completed`. It skips
`protocol.cancel` because the protocol has not acquired the line. If the application has already called
`mbMasterGroupBegin`, it must finish this unstarted exchange by calling `mbMasterGroupCancel` and
`mbMasterGroupPoll` from the owner’s context. The application keeps the current time. Do not re-enter
these functions from the group’s own notification callback. Complete each accepted periodic job through
`mbMasterPollerComplete`, even if it sent no frames.

While the current group waits for the data lock, the executor can hold up the line queue even when the
UART is free. Give the group a finite deadline and use a lock order consistent with the other device
tasks.

`MbExecutor` is independent of Modbus. The protocol supplies start/poll/event/cancel. It reports a final
status only after releasing the hardware resource. Each line runs one operation at a time and has its
own executor.

`mbExecutorSubmit` copies a small descriptor through the supplied queue interface. Keep the context and
function table valid until the final job notification. Do not reuse a job number while events from its
previous use can still arrive. Submit supports several producers if the queue does. One owner calls the
remaining API functions. An ISR must not submit through this interface. Deliver events to the owner
using an OS mechanism that preserves their contents.

The FreeRTOS adapter calls xQueueCreateStatic/xQueueSend/xQueueReceive with zero wait time. The
application owns the storage and StaticQueue_t. A full queue returns a local failure. The executor has
no internal FIFO and creates no tasks. Stop producers before `mbExecutorDrain`. Each service call drains
one accepted job and sends its completion notification.

`mbMasterGroupProtocol` services one part of a group. After `MB_GROUP_MORE`, the owner submits the
continuation at the tail of the queue. If submission fails, retain the continuation and retry later. Do
not restart a part that has already been sent. Keep `MbMasterGroupRun` and the job context valid until
the executor notification, even if the group completion callback has run. The line can still be
recovering.

See the [asynchronous example](../../examples/11_master_integration/ASYNC_LINE_EN.md) for an
implementation of these transitions. It retains a continuation when the queue is full, handles
cancellation before startup and notifies the application after both executor and transport are released.
