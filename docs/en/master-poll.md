# Periodic Master polling

[Русский](../ru/master-poll.md)

Enable `MB_FEATURE_MASTER_POLL`. Create an array of `MbPollTask` entries with stable nonzero identifiers
and positive periods. Pass the array and job submission callback to `mbMasterPollerInit`. Keep the tasks
and their contexts valid for the lifetime of the scheduler.

`MbMasterPoller` takes application-owned tasks and `uint64_t` time in milliseconds. It visits ready
tasks in round-robin order and offers at most the configured number per call. Each task has at most one
outstanding copy. The scheduler skips missed periods and preserves the original phase. The `offer`
callback only submits a job. It must not call `mbMasterPollerComplete` synchronously. The application
must call `mbMasterPollerComplete` for each accepted job, including cancelled jobs. Configure device
availability separately in `MbPollDevice`. After the failure threshold, a single request probes the
device at the configured interval.


For example, with `next_ms=100` and `period_ms=20`, a call to `mbMasterPollerStep` at 145 ms offers one
task. If the queue accepts it, the next start time is 160 ms and `skipped` increases by 2. If the queue
rejects it, the task remains eligible on the next call. Pass the actual outcome of the accepted job to
`mbMasterPollerComplete`. To request an extra poll, use `mbMasterPollerRequest`. It returns 1 if the
task is already running.

[Task fields and function declarations](../../src/yambex_master_poll.h) ·
[Line queue](master-executor.md)
