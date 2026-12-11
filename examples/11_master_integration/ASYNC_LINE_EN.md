# Asynchronous group and line queue

[Русский](ASYNC_LINE_RU.md)

`async_line.c` implements a complete group run through `MbExecutor`, including submission,
continuations, retaining work on a full queue, cancellation before startup and final notification.
`freertos_line.c` connects a static FreeRTOS queue with eight job slots. The device supplies the
UART/DMA or socket driver.

## Setup

Enable `MB_FEATURE_MASTER`, the required transport, `MB_FEATURE_MASTER_GROUPS`, `MB_FEATURE_EXECUTOR`
and `MB_FEATURE_EXECUTOR_FREERTOS`. Use empty definitions for these switches. The `master_config.h`
example already enables the first four features.

Add the following to the sources for the selected Master profile:

- `src/mb_executor.c`, `src/mb_master_executor.c`, `src/mb_executor_freertos.c`;
- `examples/11_master_integration/async_line.c`;
- `examples/11_master_integration/freertos_line.c`.

Supply the device’s FreeRTOS headers and configuration with static queue allocation enabled.

```c
static ExampleFreeRtosLine uart1;
static ExampleGroup groups[3];

/* During initialization, before communication starts: */
int status = exampleFreeRtosLineInit(&uart1, groups, 3);
```

Call `status` in an ordinary condition outside `assert` so initialization still runs with `NDEBUG`.

Each physical line has its own `ExampleFreeRtosLine` and run array. Devices of the same model can share
profiles and processing functions. Keep device data, read workspaces and active group runs separate.

## Starting a job and receiving its result

Prepare `MbMasterGroupPlan`, `MbMasterDevice` and `MbMasterEndpoint` as described in the
[main guide](../../docs/MASTER_GUIDE_EN.md). Then fill in the launch parameters:

```c
ExampleGroupLaunch launch = {0};
launch.plan = &plan;
launch.device = &device;
launch.endpoint = &endpoint;
launch.workspace = read_workspace;
launch.workspace_size = sizeof(read_workspace);
launch.version = expected_version;
launch.timeout_us = 100000; /* Example. Set this to suit the application. */
launch.transport_ctx = &uart_adapter;
launch.service = service_uart;
launch.event = handle_uart_event;
launch.done = group_done;
launch.done_ctx = &device;

int accepted = exampleGroupBegin(&groups[0], &launch, now_us);
```

`accepted == MB_MASTER_OK` indicates acceptance of the entire run even if the queue is currently full.
The application subsequently receives exactly one `group_done` call. Immediate startup rejection
produces no final callback. The `launch` structure can be local. Its fields are copied into the run
context. Objects referenced by pointers must remain valid until final notification.

The overall `timeout_us` includes the wait for initial submission, the exchange, intervals between parts
and retries to enqueue a continuation. It is separate from the timeout for a single reply. Set
individual operation time limits in `endpoint`.

`group_done(void *, const MbMasterGroupResult *)` runs only after the executor job and the transport
have been released. The result pointer belongs to `ExampleGroup`. Copy the result if you need it after
the next start. Do not free `ExampleGroup` from the notification callback. It belongs to the line’s
array. To start a new run, notify the owner and let it act after `exampleLineStep` returns. Use the
example’s final notification instead of substituting your own `run.completed`.

## Owner loop

One task, the line owner, calls all `example*` functions. Other tasks submit commands to the owner using
FreeRTOS facilities. State fields in this example are not atomic and must not be accessed from an ISR.

For each iteration:

1. Take the pending UART/DMA or socket events from the device event queue.
2. Call `exampleLineEvent(&uart1.owner, event_job_id, &event)` for each event.
3. Process start and cancel commands from device tasks.
4. Call `exampleLineStep(&uart1.owner, now_us)`.
5. Use the device’s usual task wait before the next iteration. Do not busy-wait in the service function.

Events carry their original hardware timestamps. Deliver all pending events before checking deadlines. A
single “reply received” flag cannot replace the event queue.

`service_uart` starts the prepared TX, initiates a stop on cancellation and services recovery. It
returns without waiting for the exchange to finish. `handle_uart_event` translates an event into
`mbMasterOnTx`, `mbMasterOnRtuRx`, `mbMasterOnTcpFrame` or `mbMasterOnTransportReady`.

When transmission starts, the adapter saves **two distinct numbers**:

- `uart1.owner.executor.active.id` is the executor job number for later delivery through
  `exampleLineEvent`
- `MbMasterToken` from `mbMasterGetTx` is the protocol operation number.

Use the number saved at startup. Substituting the current number could deliver a late event from the
previous part to its successor. Calling `service_uart` again does not authorize retransmission of the
same TX. Track whether transmission started and the offset already accepted by the transport.

## Continuation and cancellation

One group part occupies one FIFO job. When it finishes, the next part goes to the tail of the queue.
Jobs for other devices or protocols can run between group parts.

If the queue is full, `ExampleGroup` remains in `EXAMPLE_GROUP_WAIT_QUEUE`. The plan, next part number
and data already received are retained. The completed part is not repeated. Each service pass makes at
most one submission attempt per waiting run and rotates the starting position.

`exampleGroupCancel(&groups[0])` marks the run for cancellation. The owner then continues calling
`exampleLineStep` and delivering events until final notification:

| State | Effect |
| --- | --- |
| Not yet accepted by the queue | The group finishes without using the transport |
| Accepted by the queue but not started | The `valid` check rejects the job. The handler completes the group that has already begun |
| Exchange active | Cancellation is requested. Notification waits for TX release and line recovery |
| Continuation waiting for queue space | The continuation is removed. The result retains the confirmed part |

The same memory lifetime rules apply on timeout. To shut down a line, stop new starts, cancel its groups
and keep servicing them until all final notifications arrive. Do not discard queued work without
notification. Before using `mbExecutorDrain` directly, also cancel groups in `EXAMPLE_GROUP_WAIT_QUEUE`.
They are not yet represented in FIFO.

## Another protocol

`freertos_line.c` contains `exampleProbeProtocol`, which sends `0x55` and waits for `0xAA`. This
demonstration protocol is separate from DiBUS. You can supply your own `MbExecutorProtocol` table
instead.

Submit through `exampleLineSubmitOther` to obtain a number from the same counter used by groups. A full
queue returns `false`. The caller retains the context. The application decides whether to retry
submission. Manually assigned numbers can collide with group job numbers.

The example does not create tasks, a hardware event queue, a data mutex or a driver. Supply these in the
device integration. Write sources remain bound through pointers. The lock protects them only while one
frame is being built. Retain the prepared TX according to the transport ownership rules.

## Integration checks on the target

With the queue full, verify that the application retains the group continuation and submits it once
space is available. When cancelling an active transmission, verify that the line owner waits for TX
release before running the next job.
