# Master API reference

[Русский](../ru/master-api.md)

The function families below are grouped by application task. Search this page for a type or function
name. [Build requirements](master-configuration.md).

## Single-operation core

`MB_FEATURE_MASTER` enables `MbMaster`, `MbMasterEndpoint`, `MbMasterRequest` and `MbMasterResult`. The
`path` field identifies the path selected by the application. Specify core time intervals in
microseconds.

| Call | Requirements and result |
| --- | --- |
| `mbMasterInit` | Allocate an instance and nonoverlapping buffers for its entire lifetime. Allow at least 8 bytes for TX. For RTU, allocate at least 5 bytes for RX and enough space for the entire expected reply. For TCP, you can pass `NULL, 0` in place of a separate RX. Check the return code. |
| `mbMasterStart`, `mbMasterStartPdu` | Start the operation on an idle instance. Express `quantity` in bits or registers. Supply write data in wire byte order. After accepting a standard request, the core stores the frame in TX. |
| `mbMasterStartCustom` | Requires `MB_FEATURE_MASTER_CUSTOM_FUNCTIONS`. Keep the function descriptor and context valid until the result is released and recovery is complete. |
| `mbMasterGetTx`, `mbMasterOnTx` | A non-null pointer pins TX. Save the operation number. Report the cumulative number of bytes accepted and separate flags for transmission and buffer release. |
| `mbMasterOnRtuRx`, `mbMasterOnTcpFrame` | Pass the operation number, actual event time and either a complete TCP frame or part of an RTU frame with boundary flags. For TCP, also check the connection generation. If the core retains the frame, check `mbMasterRetainsTcpFrame` and wait for release. |
| `mbMasterPoll`, `mbMasterCancel` | Service deadlines and initiate cancellation from the owner’s context. After cancellation, the driver must still release TX. |
| `mbMasterTakeResult`, `mbMasterReleaseResult` | A successful `TakeResult` returns the result once. Read `pdu` and `pdu_size` before calling `ReleaseResult`. Check `outcome`, `exception`, `uncertain_write` and `needs_recovery`. |
| `mbMasterOnTransportReady` | After restoring the transport, pass the completed operation number. If the result required recovery, wait until this step before reusing the line. |
| `mbMasterFunctionEnabled` | Checks whether the build supports a standard function code. |

At startup, `MB_MASTER_BUSY` indicates a busy instance, `MB_MASTER_ARGUMENT` an invalid argument,
`MB_MASTER_CAPACITY` insufficient capacity and `MB_MASTER_UNSUPPORTED` an unavailable operation.
`MB_MASTER_RECONNECT` requires a new connection. Read the outcome of an accepted operation separately.
[Operation lifecycle](../MASTER_GUIDE_EN.md) · [Exceptions and results](../error_codes.en.md).

[Declarations in yambex_master.h](../../src/yambex_master.h)

```c
int mbMasterInit(MbMaster *, uint8_t *tx, uint16_t tx_capacity, uint8_t *rx, uint16_t rx_capacity);
int mbMasterStart(MbMaster *, const MbMasterEndpoint *, const MbMasterRequest *, uint32_t now_us);
int mbMasterStartPdu(MbMaster *, const MbMasterEndpoint *, const uint8_t *, uint16_t, uint32_t now_us);
int mbMasterStartCustom(MbMaster *, const MbMasterEndpoint *, const MbMasterCustomFunction *, const uint8_t *pdu, uint16_t size, uint32_t now_us);
const uint8_t *mbMasterGetTx(MbMaster *, uint16_t *size, MbMasterToken *token);
void mbMasterOnTx(MbMaster *, MbMasterToken, uint16_t cumulative_accepted, unsigned flags, int error, uint32_t event_us);
int mbMasterOnRtuRx(MbMaster *, MbMasterToken, const uint8_t *, uint16_t, unsigned flags, uint32_t event_us);
int mbMasterOnTcpFrame(MbMaster *, MbMasterToken, uint32_t generation, const uint8_t *, uint16_t, uint32_t event_us);
bool mbMasterRetainsTcpFrame(const MbMaster *);
void mbMasterPoll(MbMaster *, uint32_t now_us);
void mbMasterCancel(MbMaster *, uint32_t now_us);
void mbMasterOnTransportReady(MbMaster *, MbMasterToken);
bool mbMasterTakeResult(MbMaster *, MbMasterResult *);
int mbMasterReleaseResult(MbMaster *);
bool mbMasterFunctionEnabled(uint8_t function);
```

## Reply fields

For reads, enable `MB_FEATURE_MASTER_FIELDS` or request groups. `mbMasterFieldsCheck` checks the
descriptor and returns the required workspace size through `required`. Zero-initialize
`MbMasterFieldRun` before the first use. After the core accepts the request, call `mbMasterFieldsBegin`.
Keep the table and workspace valid until publication finishes. On `MB_FIELDS_WAITING`, call
`mbMasterFieldsPoll` again. `mbMasterFieldsCancel` cancels publication. The owner completes the
transport operation. [Timing and locking](../MASTER_FIELDS_EN.md).

[Declarations in yambex_master_fields.h](../../src/yambex_master_fields.h)

```c
int mbMasterFieldsCheck(const MbMasterField *,uint16_t count,uint8_t function, uint16_t address,uint16_t quantity,MbMasterDevice *,size_t *required);
int mbMasterFieldsBegin(MbMasterFieldRun *,MbMaster *,MbMasterDevice *, const MbMasterField *,uint16_t count,void *workspace,size_t capacity,uint32_t expected_version);
MbMasterFieldsStatus mbMasterFieldsPoll(MbMasterFieldRun *);
void mbMasterFieldsCancel(MbMasterFieldRun *);
```

## Groups and plans

Requires `MB_FEATURE_MASTER_GROUPS`. `mbMasterProfileGroup` returns the descriptor address or `NULL` for
an invalid index. Provide an array of parts for `mbMasterGroupPrepare`. An array with one slot per field
is sufficient. Keep the plan and its parts valid until all users finish. Before the first `Begin`,
zero-initialize `MbMasterGroupRun`. Each concurrent run requires its own workspace. With
`MB_FEATURE_MASTER_STATIC_PLANS` enabled, `mbMasterGroupBeginStatic` selects storage for the static
plan. After `mbMasterGroupStartNext`, service `mbMasterGroupPoll`. On `MB_GROUP_MORE`, schedule the next
part. Pass cancellation requests to `mbMasterGroupCancel`.
[Publishing results and handling errors](master-groups.md).

[Declarations in yambex_master_groups.h](../../src/yambex_master_groups.h)

```c
const MbMasterGroup *mbMasterProfileGroup(const MbMasterProfile *,uint16_t index);
int mbMasterGroupPrepare(MbMasterGroupPlan *,const MbMasterGroup *,MbMasterGroupPart *,uint16_t capacity);
int mbMasterGroupBegin(MbMasterGroupRun *,const MbMasterGroupPlan *,MbMasterDevice *, const MbMasterEndpoint *,void *workspace,size_t capacity, uint32_t expected_version,uint32_t now_us,uint32_t timeout_us);
int mbMasterGroupBeginStatic(MbMasterGroupRun *,const MbMasterGroupPlan *,MbMasterDevice *, const MbMasterEndpoint *,void *workspace,size_t capacity, uint32_t expected_version,uint32_t now_us,uint32_t timeout_us);
MbMasterGroupStatus mbMasterGroupStartNext(MbMasterGroupRun *,uint32_t now_us);
MbMasterGroupStatus mbMasterGroupPoll(MbMasterGroupRun *,uint32_t now_us);
void mbMasterGroupCancel(MbMasterGroupRun *,uint32_t now_us);
```

## Queue

Enable `MB_FEATURE_EXECUTOR` to use the executor. Pass the queue and application callbacks to
`mbExecutorInit`. `mbExecutorSubmit` reports whether the job was accepted. Keep its context valid until
completion. `mbExecutorEvent` takes the job identifier. The owner calls `mbExecutorPoll`, manages
cancellation of the active job and drains the queue. [Queue ownership](master-executor.md).

[Declarations in yambex_executor.h](../../src/yambex_executor.h)

```c
int mbExecutorInit(MbExecutor *,MbExecutorQueue);
bool mbExecutorSubmit(const MbExecutorQueue *,const MbExecutorJob *);
void mbExecutorPoll(MbExecutor *,uint32_t now_us);
void mbExecutorEvent(MbExecutor *,uint64_t job_id,const void *);
void mbExecutorCancelActive(MbExecutor *,uint32_t now_us);
void mbExecutorDrain(MbExecutor *,uint32_t now_us);
```

## Static FreeRTOS queue

With `MB_FEATURE_EXECUTOR_FREERTOS` enabled, pass the control structure, queue storage, byte capacity
and queue depth. Keep them valid throughout operation. Call from a task with zero wait time. To service
one group part, use `mbMasterGroupProtocol` from the
[Master adapter](../../src/yambex_master_executor.h).

[Declarations in yambex_executor_freertos.h](../../src/yambex_executor_freertos.h)

```c
int mbExecutorFreeRtosQueue(MbExecutorQueue *out,StaticQueue_t *control, uint8_t *storage,size_t storage_size,UBaseType_t depth);
```

## Periodic polling

With `MB_FEATURE_MASTER_POLL` enabled, keep the task array valid throughout the scheduler’s lifetime.
`mbMasterPollerStep` returns the number of accepted jobs. Report completion for every accepted job,
including cancelled jobs. Specify time in milliseconds.
[Calculating the next period and requesting an extra poll](master-poll.md).

[Declarations in yambex_master_poll.h](../../src/yambex_master_poll.h)

```c
int mbMasterPollerInit(MbMasterPoller *,MbPollTask *,uint16_t,MbPollOffer,void *);
uint16_t mbMasterPollerStep(MbMasterPoller *,uint64_t now_ms,uint16_t max_offers);
void mbMasterPollerComplete(MbPollTask *,bool success,uint64_t now_ms);
int mbMasterPollerRequest(MbPollTask *,uint64_t now_ms);
```

## Device discovery

With `MB_FEATURE_MASTER_DISCOVERY` enabled, pass the profile array and an external state array with one
slot per profile. The result callback uses the reply while it is available. When stopping, wait for the
result of any previously accepted probe. [Probe requirements and status values](master-discovery.md).

[Declarations in yambex_master_discovery.h](../../src/yambex_master_discovery.h)

```c
int mbMasterDiscoveryInit(MbMasterDiscovery *,const MbDiscoveryProfile *,uint16_t, MbDiscoveryCandidate *,const uint8_t *known,uint16_t known_count,uint8_t first,uint8_t last, uint64_t deadline_ms,uint32_t probe_cost_ms,uint32_t minimum_gap_ms, bool (*offer)(void *,uint8_t,const MbMasterRequest *),void (*found)(void *,const MbDiscoveryResult *),void *);
void mbMasterDiscoveryStep(MbMasterDiscovery *,uint64_t now_ms);
void mbMasterDiscoveryResult(MbMasterDiscovery *,const MbMasterResult *,uint64_t now_ms);
void mbMasterDiscoveryPause(MbMasterDiscovery *,bool pause);
void mbMasterDiscoveryStop(MbMasterDiscovery *);
```
