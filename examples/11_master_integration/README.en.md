# Master: from one request to groups

[Русский](README.md)

`main.c` is a runnable example of two independent lines using one model profile. Data bindings refer to
named fields. The example runs both read publication modes. A short lock protects construction of each
write without copying the entire group. The example uses a simulated transport.

From the package root:

```sh
gcc -std=c99 -Isrc -Iexamples/11_master_integration \
  -DYAMBEX_PROJECT_CONFIG_HEADER=master_config.h \
  src/mb_crc.c src/mb_master.c src/mb_master_groups.c \
  examples/11_master_integration/main.c -o master-example
```

For whole-group publication, select `MB_GROUP_PUBLISH_COMPLETE` and allocate `plan.workspace_size` bytes
after preparing the plan. The example reads two fields in two requests. In whole-group mode, the
previous values remain visible until the second reply. The example’s `locked` simulates serialized
access. On the device, replace it with a nonblocking attempt to acquire a shared mutex. A plain `bool`
does not synchronize tasks.

Additional examples:

- `coexist.c` uses independent Master RTU and Slave TCP contexts with a direct map. The device supplies
  the transport and a mutex shared by users of published data.
- `rid_single.c` runs FC03 at address 999 for 15 registers with a 30 ms reply timeout.
- `tcp_receive.c` passes a complete frame from a separate accumulation buffer. Keep the accepted buffer
  unchanged while `mbMasterRetainsTcpFrame` returns `true`. After result release or rejection of a stale
  candidate during a TX event, the next example call releases the accumulation buffer and clears
  `pinned`. To release it without supplying new bytes, call with `size=0`.
- `async_line.c` and `freertos_line.c` demonstrate asynchronous group execution with a static line
  queue, retained continuations when full, cancellation before and after startup, and one final
  notification after transport release. [Setup and owner loop](ASYNC_LINE_EN.md). For FreeRTOS, enable
  `MB_FEATURE_EXECUTOR_FREERTOS` and provide the device OS headers and configuration. The second
  demonstration protocol is separate from the DiBUS driver.

The transport adapter’s `service` must handle TX retention, failure, cancellation and recovery. It must
not wait for UART within the call. On cancellation, it detects the finishing state and initiates
hardware buffer release. Start a new job only after buffer release and line recovery. Before
`mbExecutorPoll`, deliver pending events through `mbExecutorEvent`. Do not defer them to `service`,
which runs after deadline checks.

The owner runs completion callbacks outside the queue lock. On `MB_GROUP_MORE`, submit the next part at
the tail. If the queue is full, retain the continuation. Do not re-enter the same executor’s service
function from a callback.

For the exact contract, see [Master guide](../../docs/MASTER_GUIDE_EN.md). The Slave uses its own
`MbBase` and transport. It shares no mutable context with the Master. The device protects shared
application data.

## Separate Master configuration and AVR

`master_options.h` contains only Master settings. Select it with
`-DYAMBEX_MASTER_CONFIG_HEADER=master_options.h`. The example’s common `master_config.h` includes this
file for the build command above. In the device, keep Master settings in their own file and pass both
header selectors to every translation unit.

In `main.c`, use `MB_MASTER_TABLE` for the field and group tables and `MB_MASTER_TABLE_PRE/POST` for the
profile. Use `mbMasterProfileGroup` to select a group. On AVR, the default descriptor placement is
`PROGMEM` in the first 64 KiB of flash. For RAM, enable `MB_MASTER_TABLE_IN_RAM`. Application data,
plans and run state remain in RAM. The example runs a desktop exchange. Supply board-specific AVR
firmware separately.

The `bool locked` protection in `main.c` assumes sequential execution without an OS. For FreeRTOS, use
the [static mutex example](../reference/mb_freertos_mutex.c) and follow the
[priority and request boundary requirements](../../docs/en/technical/integration-boundaries.md).
Whole-group publication makes local reads coherent. Each outgoing remote write remains a separate
operation.


The simulated RTU transport in `main.c` fills the assigned RX buffer directly. Calling `mbMasterOnRtuRx`
with `START | END` accepts those bytes without another copy. On the device, first stop UART/DMA writes,
then retain the accepted RX buffer until result release.
[RX requirements](../../docs/MASTER_GUIDE_EN.md#receiving-an-rtu-reply-directly-into-the-assigned-rx).
