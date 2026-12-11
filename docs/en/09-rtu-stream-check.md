# Receiving and sending Modbus RTU frames

[Русский](../ru/09-rtu-stream-check.md)

The serial driver collects the address, function code, data and two CRC checksum bytes. Set the RTU
timing intervals for the chosen baud rate and character format. Silence on the line marks the boundary
between frames. A matching CRC alone does not establish that the sender has finished the frame. For
RS-485, switch direction after physical transmission completes, when the final character has left the
transmitter.

**Slave.** Pass the complete frame to `mbProcessFrame`. The send callback must accept the entire reply
or report a failure. For asynchronous transmission, copy the data into a buffer owned by the driver
until completion. If the request and reply share a buffer, define when that buffer can be reused.

**Master.** Check receive-buffer ownership before enabling DMA. Deliver the operation number and actual
event timestamps through `mbMasterOnTx` and `mbMasterOnRtuRx`. For a complete frame, use
`MB_MASTER_RX_START | MB_MASTER_RX_END`. For an invalid gap within a frame, the adapter reports
`MB_MASTER_RX_BAD_GAP`. The reply timeout begins when request transmission completes.
[Buffer ownership and line recovery](../MASTER_GUIDE_EN.md).

## Calculating the CRC

```c
uint16_t crc = mbCrcInit();
for (uint16_t i = 0u; i < rx_len; ++i) {
    crc = mbCrcUpdate(crc, rx[i]);
}
```

For a complete frame, including its CRC, `mbRtuCrcIsComplete(crc)` checks that the remainder is zero. A
valid CRC alone does not establish a frame boundary or a valid function. `MB_CRC_LOOKUP_TABLE` selects
table-based calculation. Otherwise the core calculates the result bit by bit.

## Stream state

At the start of a new frame, call `mbRtuStreamCheckInit(...)`. Pass each received byte to
`mbRtuStreamCheckUpdate(...)`. After detecting a boundary, obtain `MbRtuStreamResult` through
`mbRtuStreamCheckResult(&mb, &check)`.

| Status | Meaning |
| --- | --- |
| `MB_RTU_STREAM_NOT_READY` | Too short for the known request format or longer than the maximum. |
| `MB_RTU_STREAM_INVALID` | The length permits a check, but CRC does not match. |
| `MB_RTU_STREAM_NOT_FOR_US` | CRC is valid and the frame is addressed to another device. |
| `MB_RTU_STREAM_PROCESSABLE` | The frame can be passed to the main processing function. |

The `validation_status` field gives the specific reason. `PROCESSABLE` permits an unsupported function
so that the core can return an exception for a unicast request. A four-byte FC3 prefix is incomplete and
returns `NOT_READY` even if the CRC of those four bytes matches.

## Linear and ring buffers

For a frame in contiguous memory, pass the address of its first byte and its length. If the frame starts
inside a larger buffer, do not pass the start of that buffer. If the frame wraps around the end of a
ring buffer, copy it into contiguous memory or enable `MB_FEATURE_FRAME_READER`.

The read callback copies the requested byte count at an offset relative to the frame start and returns
zero on success. Example with bounds checks:

```c
typedef struct {
    const uint8_t* ring;
    uint16_t size;
    uint16_t start;
    uint16_t length;
} AppRingFrame;

static int8_t read_ring_frame(uint16_t offset, uint8_t* dst,
                              uint16_t len, void* ctx)
{
    const AppRingFrame* frame = (const AppRingFrame*)ctx;
    if (!frame || !frame->ring || !dst || frame->size == 0u ||
        frame->start >= frame->size || frame->length > frame->size ||
        (uint32_t)offset + len > frame->length) {
        return -1;
    }
    for (uint16_t i = 0u; i < len; ++i) {
        uint32_t index = (uint32_t)frame->start + offset + i;
        dst[i] = frame->ring[index % frame->size];
    }
    return 0;
}
```

Pass this callback, its context and the length to `mbProcessFrameFromReader(...)` using the declaration
in `yambex.h`. Keep the entire frame unchanged until the call returns. Prevent DMA reception from
overwriting the region being read. The source must not overlap the output buffer.

Sharing one contiguous buffer with the ordinary `mbProcessFrame(...)` requires `MB_SHARED_FRAME_BUFFER`.
This setting is incompatible at compile time with `MB_CLEAR_INPUT_AFTER_PROCESS` and
`MB_CLEAR_OUTPUT_AFTER_SEND`. Partial overlap is always invalid.

## Addresses

Frames with other RTU addresses are normal traffic on a shared line. The main processing path ignores
them before calculating the full CRC. Stream validation can have already calculated CRC and can return
`NOT_FOR_US`.

Address `0` designates an RTU broadcast request. The `is_broadcast` field marks the broadcast. The core
sends no reply. With `MB_DISABLE_BROADCAST`, the core ignores address `0`. Stream validation does not
perform writes or bypass map restrictions.

For a complete receive-layer example, see
[08_rx_buffer_pipeline](../../examples/08_rx_buffer_pipeline/README.en.md). For the detailed contract,
see the [integration model](02-integration-model.md).
