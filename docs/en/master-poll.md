# Periodic Master polling

[Русский](../ru/master-poll.md)

Enable `MB_FEATURE_MASTER_POLL`. Create an array of `MbPollTask` entries with stable nonzero identifiers
and positive periods. Pass the array and job submission callback to `mbMasterPollerInit`. Keep the tasks
and their contexts valid for the lifetime of the scheduler.

`MbMasterPoller` takes application-owned tasks and `uint64_t` time in milliseconds. It visits ready
tasks in round-robin order and offers at most the configured number per call. Each task has at most one
outstanding copy. Regular polling skips missed periods and preserves the current phase. The `offer`
callback only submits a job. It must not call `mbMasterPollerComplete` synchronously. The application
must call `mbMasterPollerComplete` for each accepted job, including cancelled jobs. For a group that
spans several requests, complete the poll task after the entire group finishes. `MB_GROUP_MORE`
leaves the task pending.

Bind tasks for the same device to one `MbPollDevice` to share its failure counter. A nonzero
`failure_limit` enables tracking and requires a positive `probe_interval_ms`. Every accepted job
completed with `success=false` counts as a failure, including a local cancellation reported this way.
Rejection in `offer` leaves the task eligible and adds no device failure. At the threshold, the
device goes offline. Once `next_probe_ms` is reached, the poller offers the next eligible task as a
probe and allows only one probe in flight. A failed probe starts another interval, and a successful
completion clears the failure count and restores normal scheduling. Jobs for other devices stay
eligible under their own schedules.

For example, with `next_ms=100` and `period_ms=20`, a call to `mbMasterPollerStep` at 145 ms offers one
task. If the queue accepts it, the next start time is 160 ms and `skipped` increases by 2. If the queue
rejects it, the task remains eligible on the next call. Pass the actual outcome of the accepted job to
`mbMasterPollerComplete`. A successful `mbMasterPollerRequest` returns 0 and sets `next_ms` to the supplied time. This shifts the periodic schedule. Offline probe limits still apply. The call returns 1 while a job is queued or running and creates no second copy. A null pointer or disabled task returns −1.

[Task fields and function declarations](../../src/yambex_master_poll.h) ·
[Line queue](master-executor.md)
