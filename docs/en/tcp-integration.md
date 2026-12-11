# Receiving and sending Modbus TCP frames

[Русский](../ru/tcp-integration.md)

Allocate separate state for each connection. The adapter reads the socket stream, assembles a complete
frame and sends the reply on the same connection. Bytes 4 and 5 of the first six MBAP header bytes give
the length of the remaining frame, high byte first. This length includes the unit identifier and the
function body. The complete frame size is `6 + length`. A TCP frame carries no RTU checksum.

## Extracting a frame from incoming bytes

1. Call `mbTcpFramerInit` with a dedicated buffer. Initialization requires at least 8 bytes. Allow 260
   bytes to accommodate all standard frames.
2. Pass the next chunk from the socket to `mbTcpFramerFeed`. Read the number of bytes consumed from
   `consumed`. For a return value of 0, retain the accumulated bytes and wait for more data. For a
   return value of 1, pass the complete frame to the handler.
3. Retain the unused portion of the chunk. For example, one socket read can return two complete 12-byte
   FC03 requests. The first call consumes 12 of the 24 bytes. After releasing the first frame, pass the
   remaining 12 bytes to the framer.
4. Call `mbTcpFramerConsume` after you finish using the frame. For an invalid length, the receive
   function returns −1 and marks the stream as damaged. Restore the connection and reinitialize the
   state.

## Slave

[![Processing two requests from one TCP chunk](../uml/svg/tcp_receive_sequence.en.svg)](../uml/svg/tcp_receive_sequence.en.svg)

Enable `MB_ENABLE_TCP`. After initializing `MbBase`, select `MB_MODE_TCP` with `mbSetProtocolMode`. Pass
the complete frame, including its MBAP header, to `mbProcessFrame`. The core uses the request’s
transaction identifier in the reply. After a partial socket write, retain the unsent bytes in adapter
storage. Return `MB_SEND_OK` when the transport has taken responsibility for the entire reply. Each
independently serviced session needs its own instance and output buffer.

## Master

Enable `MB_FEATURE_MASTER_TCP`. Assign the connection a nonzero generation (`generation`) and change it
when a new connection opens. Pass the frame, operation number and connection generation to
`mbMasterOnTcpFrame`. With `MB_MASTER_FRAME_RETAINED`, the core can retain the buffer until the result
is released. Check `mbMasterRetainsTcpFrame` before calling `mbTcpFramerConsume`. For
`MB_MASTER_FRAME_CLOSE`, restore the connection. While waiting for a reply, service `mbMasterPoll` using
a monotonic clock.

[Frame assembler](../../src/yambex_tcp_framer.h) ·
[Master receive example](../../examples/11_master_integration/tcp_receive.c) ·
[Accumulating input for Slave](../../examples/reference/mb_tcp_accumulator.c)
