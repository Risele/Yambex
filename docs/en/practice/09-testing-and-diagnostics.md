# Exchange diagnostics

[Русский](../../ru/practice/09-testing-and-diagnostics.md)

Identify the role and transport. Record the device address, function code, start address, quantity,
frame and event time. For Slave, record the result of `mbProcessFrame`. For Master, retrieve
`MbMasterResult` before releasing its buffer.

| Symptom | What to check | How to interpret the result |
| --- | --- | --- |
| No RTU reply | Check the address, frame boundaries and checksum. Compare the frame with the one in the [first exchange](../01-quick-start.md). | A frame addressed to another device or a damaged frame can produce `MB_PROCESS_IGNORED`. For address 0, the result of a broadcast write is visible only on the device. |
| The TCP connection received bytes, but processing has not started | Compare the accumulated byte count with `6 + length` from the MBAP header. Check `consumed`. | If `mbTcpFramerFeed` returns zero, the frame is incomplete. A negative result requires stream recovery. |
| The client received exception `0x02` | Compare the address space, start address, field width and full request range with the map. Then check the exception code configured for access denial. | Adjacent addresses can belong to another field or to a gap. Finding the first address does not establish access to the full range. |
| The second port received `0x06` on a write | Identify who holds `MbWriteGuard`, when `leave` is called and whether the internal or external busy state is active. | If acquisition fails, the core rejects the write before accessing data. A long send on the first port keeps the guard held longer. [Port synchronization](../02-integration-model.md). |
| Some values changed before the exception | Check `MB_WRITE_POLICY`, the setter phase and the first rejected item. Read the values back if access is permitted. | The [write policy](../write-policies.md) determines which earlier values and callback effects persist. |
| The Slave changed the field, but the client received no confirmation | Compare `application_success` with `send_attempted` and `send_status`. | `MB_SEND_FAILED` reports a send failure. Before retrying, determine the current values and whether the action can safely be repeated. |
| The Master does not produce a result after transmission | Check the operation number, actual event times and both flags, `MB_MASTER_TX_SENT` and `MB_MASTER_TX_RELEASED`. Call `mbMasterPoll` even when no data arrive. | While the driver holds TX, the core waits for its release. After the deadline, check `needs_recovery` before starting the next operation. |
| The Master received a reply, but the application still reads the old values | Check the result of `mbMasterFieldsPoll` and whether the data lock is available. | `MB_FIELDS_WAITING` can mean that publication is pending even though RX has already been released. Continue servicing the same field operation. [Publication example](../../../examples/13_master_fields/README.en.md). |

[Exception codes and function results](../../error_codes.en.md) ·
[Examples by task](../../../examples/README.en.md)
