# UML diagrams of the exchange

[Русский](UML_DIAGRAMS.md)

Choose a diagram by role and operation. The diagrams show the order of calls. Optional application
callbacks participate only if enabled and bound to the instance. Select an image to open it at full
size.

## Slave components

Follow a complete frame through the map to the application data and the send callback.

[![Slave components](uml/svg/modbus_component_overview.en.svg)](uml/svg/modbus_component_overview.en.svg)

[Operation description](en/00-overview.md) · [PlantUML source](uml/modbus_component_overview.en.puml)

## Successful RTU read

The Slave receives FC03, reads the value and passes the reply to the transport. MB_SEND_OK means that
the transport accepted the bytes. Physical transmission can finish later.

[![Successful RTU read](uml/svg/rtu_request_success_sequence.en.svg)](uml/svg/rtu_request_success_sequence.en.svg)

[Operation description](en/01-quick-start.md) ·
[PlantUML source](uml/rtu_request_success_sequence.en.puml)

## Causes of RTU rejection

For a unicast request, distinguish no reply, a protocol exception and failure to acquire the shared
write guard. The Slave sends no reply to a broadcast request.

[![Causes of RTU rejection](uml/svg/rtu_exception_sequence.en.svg)](uml/svg/rtu_exception_sequence.en.svg)

[Operation description](error_codes.en.md) · [PlantUML source](uml/rtu_exception_sequence.en.puml)

## Reading registers

After admitting the request, the core checks the range, reads the value through a pointer or getter and
builds the reply.

[![Reading registers](uml/svg/register_read_activity.en.svg)](uml/svg/register_read_activity.en.svg)

[Operation description](en/03-register-model.md) · [PlantUML source](uml/register_read_activity.en.puml)

## Choosing a write policy

DIRECT applies values in order. PREVALIDATE separates validation from application. BUFFERED commits the
staged values to direct fields after preparation succeeds.

[![Choosing a write policy](uml/svg/register_write_activity.en.svg)](uml/svg/register_write_activity.en.svg)

[Operation description](en/write-policies.md) · [PlantUML source](uml/register_write_activity.en.puml)

## After a write

After attempting to send the reply, the core calls the handlers for the affected ranges. The success
parameter reports the outcome of the write.

[![After a write](uml/svg/post_write_handlers_activity.en.svg)](uml/svg/post_write_handlers_activity.en.svg)

[Operation description](en/08-post-write-handlers.md) ·
[PlantUML source](uml/post_write_handlers_activity.en.puml)

## Concurrent writes through two ports

The first port holds MbWriteGuard until processing finishes. If the second port cannot acquire the
guard, a unicast request receives exception 0x06.

[![Concurrent writes through two ports](uml/svg/WRITE_CALL_FLOW.en.svg)](uml/svg/WRITE_CALL_FLOW.en.svg)

[Operation description](en/02-integration-model.md) · [PlantUML source](WRITE_CALL_FLOW.en.puml)

## One Master request over RTU

The line owner reports transmission and reception, takes the result and releases it. If no reply
arrives, calling mbMasterPoll allows the core to finish the request when its deadline expires.

[![One Master request over RTU](uml/svg/master_rtu_sequence.en.svg)](uml/svg/master_rtu_sequence.en.svg)

[Operation description](MASTER_GUIDE_EN.md) · [PlantUML source](uml/master_rtu_sequence.en.puml)

## Two frames in a TCP stream

One socket read can return several frames. The adapter retains the unconsumed bytes, submits the first
request to the Slave and releases the framer buffer before processing the second request.

[![Two FC03 requests in one socket read](uml/svg/tcp_receive_sequence.en.svg)](uml/svg/tcp_receive_sequence.en.svg)

[Operation description](en/tcp-integration.md) · [PlantUML source](uml/tcp_receive_sequence.en.puml)
